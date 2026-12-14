#include "receiver_display_state.h"

#define CL_RECEIVER_KNOWN_CAPABILITIES CL_RECEIVER_CAP_ALT_SCREEN

static int valid_geometry(const CLReceiverDisplayGeometry *geometry);
static int geometry_equal(const CLReceiverDisplayGeometry *left,
                          const CLReceiverDisplayGeometry *right);
static int owner_is_current(const CLReceiverDisplayState *state,
                            const CLInfoSessionView *owner,
                            uint64_t generation);

static void lab_release_values(const CLCFAPI *api, CLCFTypeRef *keys,
                               CLCFTypeRef *values, size_t count) {
    size_t i;
    if (!api || !api->release) return;
    for (i = 0; i < count; ++i) {
        if (keys[i]) api->release(keys[i]);
        if (values[i]) api->release(values[i]);
    }
}

static int lab_expect_number(const CLCFAPI *api, CLCFTypeRef dictionary,
                             const char *name, int64_t expected) {
    CLCFTypeRef key = api->string_create_utf8(name);
    CLCFTypeRef value = key ? api->dictionary_get_value(dictionary, key) : 0;
    CLCFTypeRef number = api->number_create_i64(expected);
    int matches = value && number && api->equal(value, number);
    if (key) api->release(key);
    if (number) api->release(number);
    return matches;
}

static int lab_expect_rect(const CLCFAPI *api, CLCFTypeRef rect,
                           int32_t x, int32_t y, int32_t width,
                           int32_t height) {
    return rect && api->is_dictionary(rect) &&
           lab_expect_number(api, rect, "originXPixels", x) &&
           lab_expect_number(api, rect, "originYPixels", y) &&
           lab_expect_number(api, rect, "widthPixels", width) &&
           lab_expect_number(api, rect, "heightPixels", height);
}

static int lab_set_number(const CLCFAPI *api, CLCFMutableDictionaryRef dict,
                          const char *name, int64_t value) {
    CLCFTypeRef key = api->string_create_utf8(name);
    CLCFTypeRef number = api->number_create_i64(value);
    CLCFTypeRef stored;
    int matches = 0;
    if (key && number) {
        api->dictionary_set_value(dict, key, number);
        stored = api->dictionary_get_value(dict, key);
        matches = stored && api->equal(stored, number);
    }
    if (key) api->release(key);
    if (number) api->release(number);
    return matches;
}

static int lab_set_object(const CLCFAPI *api, CLCFMutableDictionaryRef dict,
                          const char *name, CLCFTypeRef object) {
    CLCFTypeRef key = api->string_create_utf8(name);
    CLCFTypeRef stored;
    int matches = 0;
    if (key && object) {
        api->dictionary_set_value(dict, key, object);
        stored = api->dictionary_get_value(dict, key);
        /* Callback tables are prevalidated as retaining; identity confirms
         * the inserted nested object is the one returned by this adapter. */
        matches = stored == object;
    }
    if (key) api->release(key);
    return matches;
}

static CLCFMutableDictionaryRef lab_create_rect(
    const CLCFAPI *api, const CLDisplayProfile *profile,
    int32_t x, int32_t y, int32_t width, int32_t height) {
    CLCFMutableDictionaryRef rect = api->dictionary_create_mutable(
        4, profile->dictionary_key_callbacks,
        profile->dictionary_value_callbacks);
    if (!rect || !lab_set_number(api, rect, "originXPixels", x) ||
        !lab_set_number(api, rect, "originYPixels", y) ||
        !lab_set_number(api, rect, "widthPixels", width) ||
        !lab_set_number(api, rect, "heightPixels", height)) {
        if (rect) api->release(rect);
        return 0;
    }
    return rect;
}

static int lab_api_is_complete(const CLCFAPI *api,
                               const CLDisplayProfile *profile) {
    return api && profile && api->dictionary_create_mutable &&
           api->dictionary_set_value && api->dictionary_get_value &&
           api->is_array && api->is_dictionary && api->uuid_equal &&
           api->array_get_count && api->array_get_value_at_index &&
           api->array_create_mutable && api->array_append_value &&
           api->string_create_utf8 && api->number_create_i64 && api->equal &&
           api->is_type111 && api->dictionary_callbacks_are_verified_retaining &&
           api->array_callbacks_are_verified_retaining &&
           api->release && profile->dictionary_key_callbacks &&
           profile->dictionary_value_callbacks &&
           api->dictionary_callbacks_are_verified_retaining(
               profile->dictionary_key_callbacks,
               profile->dictionary_value_callbacks) &&
           profile->array_callbacks &&
           api->array_callbacks_are_verified_retaining(profile->array_callbacks);
}

/* Match valid_lab_geometry in the independent host plist reader. */
static int within_lab_limits(const CLReceiverDisplayGeometry *geometry) {
    return geometry->logical_width_px <= 4096 &&
           geometry->logical_height_px <= 4096 &&
           geometry->physical_width_mm <= 1000 &&
           geometry->physical_height_mm <= 1000;
}

/* Offline inputs have no receiver binding. Only registration supplies one,
 * and it must survive every callback that can invalidate the generation. */
typedef struct {
    const CLDisplayProfile *profile;
    CLReceiverDisplayGeometry secondary_geometry;
    unsigned lab_max_fps;
    const CLReceiverDisplayState *receiver;
    const CLInfoSessionView *owner;
    uint64_t generation;
} LabInputs;

static int lab_inputs_current(const LabInputs *input) {
    return !input->receiver ||
        (owner_is_current(input->receiver, input->owner, input->generation) &&
         input->receiver->profile == input->profile &&
         input->receiver->lab_max_fps == input->lab_max_fps &&
         geometry_equal(&input->receiver->secondary_geometry, &input->secondary_geometry));
}

/* This protocol-informed lab profile carries pixel and presentation geometry.
 * Its field names/shape are comparative evidence, not a Honda contract. */
static CLReceiverDisplayResult lab_validate_descriptor(
    const LabInputs *input, const CLCFAPI *api,
    CLCFTypeRef primary_displays, CLCFTypeRef descriptor) {
    static const char *const field_names[] = {
        "type", "uuid", "widthPixels", "heightPixels"
    };
    CLCFTypeRef keys[4] = {0}, expected[4] = {0};
    CLCFTypeRef areas_key = 0, areas = 0, area = 0, safe_area = 0;
    CLCFIndex count, i;
    CLReceiverDisplayResult result = CL_RECEIVER_DISPLAY_INVALID_ARGUMENT;

    if (!lab_inputs_current(input) ||
        (input->receiver && input->receiver->primary_displays != primary_displays))
        return CL_RECEIVER_DISPLAY_STALE_GENERATION;
    if (!valid_geometry(&input->secondary_geometry))
        return CL_RECEIVER_DISPLAY_INVALID_GEOMETRY;
    if (!input->lab_max_fps || input->lab_max_fps > 120 ||
        !within_lab_limits(&input->secondary_geometry))
        return CL_RECEIVER_DISPLAY_INVALID_GEOMETRY;
    if (!cl_info_uuid_is_canonical(input->profile->uuid) ||
        !lab_api_is_complete(api, input->profile) ||
        !api->is_array(primary_displays))
        return CL_RECEIVER_DISPLAY_INVALID_ARGUMENT;

    if (!lab_inputs_current(input))
        return CL_RECEIVER_DISPLAY_STALE_GENERATION;
    count = api->array_get_count(primary_displays);
    if (!lab_inputs_current(input))
        return CL_RECEIVER_DISPLAY_STALE_GENERATION;
    if (count < 1 || count > CL_INFO_MAX_EXISTING_DISPLAYS)
        return CL_RECEIVER_DISPLAY_INVALID_ARGUMENT;
    for (i = 0; i < count; ++i) {
        CLCFTypeRef primary = api->array_get_value_at_index(primary_displays, i);
        if (!primary || !api->is_dictionary(primary))
            return CL_RECEIVER_DISPLAY_INVALID_ARGUMENT;
        if (descriptor && descriptor == primary)
            return CL_RECEIVER_DISPLAY_DUPLICATE;
    }

    for (i = 0; i < 4; ++i) {
        keys[i] = api->string_create_utf8(field_names[i]);
        if (!keys[i]) goto done;
    }
    expected[0] = api->number_create_i64(111);
    if (!lab_inputs_current(input)) goto done;
    expected[1] = api->string_create_utf8(input->profile->uuid);
    expected[2] = api->number_create_i64(input->secondary_geometry.logical_width_px);
    expected[3] = api->number_create_i64(input->secondary_geometry.logical_height_px);
    if (!expected[0] || !expected[1] || !expected[2] || !expected[3])
        goto done;

    for (i = 0; i < count; ++i) {
        CLCFTypeRef primary = api->array_get_value_at_index(primary_displays, i);
        CLCFTypeRef primary_uuid = api->dictionary_get_value(primary, keys[1]);
        CLCFTypeRef primary_type = api->dictionary_get_value(primary, keys[0]);
        /* Absent identity cannot establish that the candidate is distinct. */
        if (!lab_inputs_current(input)) goto done;
        if (!primary_uuid) goto done;
        if (api->uuid_equal(primary_uuid, input->profile->uuid) ||
            (primary_type && api->is_type111(primary_type))) {
            result = CL_RECEIVER_DISPLAY_DUPLICATE;
            goto done;
        }
    }
    if (!descriptor) {
        result = CL_RECEIVER_DISPLAY_OK;
        goto done;
    }
    if (!api->is_dictionary(descriptor)) goto done;
    for (i = 0; i < 4; ++i) {
        CLCFTypeRef value = api->dictionary_get_value(descriptor, keys[i]);
        if (!value || !api->equal(value, expected[i])) goto done;
    }
    if (!lab_expect_number(api, descriptor, "maxFPS", input->lab_max_fps) ||
        !lab_expect_number(api, descriptor, "widthPhysical",
            input->secondary_geometry.physical_width_mm) ||
        !lab_expect_number(api, descriptor, "heightPhysical",
            input->secondary_geometry.physical_height_mm) ||
        !lab_expect_number(api, descriptor, "initialViewArea", 0))
        goto done;
    areas_key = api->string_create_utf8("viewAreas");
    areas = areas_key ? api->dictionary_get_value(descriptor, areas_key) : 0;
    if (!areas || !api->is_array(areas) || api->array_get_count(areas) != 1)
        goto done;
    area = api->array_get_value_at_index(areas, 0);
    if (!lab_expect_rect(api, area, 0, 0,
            input->secondary_geometry.logical_width_px,
            input->secondary_geometry.logical_height_px))
        goto done;
    {
        CLCFTypeRef safe_key = api->string_create_utf8("safeArea");
        safe_area = safe_key ? api->dictionary_get_value(area, safe_key) : 0;
        if (safe_key) api->release(safe_key);
    }
    if (!lab_expect_rect(api, safe_area,
            input->secondary_geometry.presentation_x_px,
            input->secondary_geometry.presentation_y_px,
            input->secondary_geometry.presentation_width_px,
            input->secondary_geometry.presentation_height_px))
        goto done;
    result = CL_RECEIVER_DISPLAY_OK;
done:
    lab_release_values(api, keys, expected, 4);
    if (areas_key) api->release(areas_key);
    return lab_inputs_current(input)
        ? result : CL_RECEIVER_DISPLAY_STALE_GENERATION;
}

static CLReceiverDisplayResult lab_create_descriptor(
    const LabInputs *input, const CLCFAPI *api,
    CLCFTypeRef primary_displays, CLCFTypeRef *out_descriptor) {
    CLCFTypeRef uuid = 0;
    CLCFMutableDictionaryRef area = 0, safe_area = 0, descriptor = 0;
    void *areas = 0;
    CLReceiverDisplayResult result;

    if (out_descriptor) *out_descriptor = 0;
    if (!out_descriptor) return CL_RECEIVER_DISPLAY_INVALID_ARGUMENT;
    result = lab_validate_descriptor(input, api,
                                     primary_displays, 0);
    if (result != CL_RECEIVER_DISPLAY_OK) return result;
    uuid = api->string_create_utf8(input->profile->uuid);
    if (!lab_inputs_current(input)) goto stale;
    safe_area = lab_create_rect(api, input->profile,
        input->secondary_geometry.presentation_x_px,
        input->secondary_geometry.presentation_y_px,
        input->secondary_geometry.presentation_width_px,
        input->secondary_geometry.presentation_height_px);
    if (!lab_inputs_current(input)) goto stale;
    area = lab_create_rect(api, input->profile, 0, 0,
        input->secondary_geometry.logical_width_px,
        input->secondary_geometry.logical_height_px);
    if (!lab_inputs_current(input)) goto stale;
    areas = api->array_create_mutable(1, input->profile->array_callbacks);
    if (!uuid || !safe_area || !area || !areas) goto allocation_failed;
    if (!lab_set_object(api, area, "safeArea", safe_area) ||
        !api->array_append_value(areas, area) ||
        api->array_get_count(areas) != 1 ||
        api->array_get_value_at_index(areas, 0) != area)
        goto allocation_failed;
    if (!lab_inputs_current(input)) goto stale;
    descriptor = api->dictionary_create_mutable(
        9, input->profile->dictionary_key_callbacks,
        input->profile->dictionary_value_callbacks);
    if (!descriptor) goto allocation_failed;
    if (!lab_set_number(api, descriptor, "type", 111) ||
        !lab_set_number(api, descriptor, "maxFPS", input->lab_max_fps) ||
        !lab_set_object(api, descriptor, "uuid", uuid) ||
        !lab_set_number(api, descriptor, "widthPixels",
            input->secondary_geometry.logical_width_px) ||
        !lab_set_number(api, descriptor, "heightPixels",
            input->secondary_geometry.logical_height_px) ||
        !lab_set_number(api, descriptor, "widthPhysical",
            input->secondary_geometry.physical_width_mm) ||
        !lab_set_number(api, descriptor, "heightPhysical",
            input->secondary_geometry.physical_height_mm) ||
        !lab_set_number(api, descriptor, "initialViewArea", 0) ||
        !lab_set_object(api, descriptor, "viewAreas", areas)) {
        result = CL_RECEIVER_DISPLAY_INVALID_ARGUMENT;
        goto fail;
    }
    api->release(uuid);
    api->release(safe_area);
    api->release(area);
    api->release(areas);
    *out_descriptor = descriptor;
    return CL_RECEIVER_DISPLAY_OK;

stale:
    result = CL_RECEIVER_DISPLAY_STALE_GENERATION;
    goto fail;
allocation_failed:
    result = CL_RECEIVER_DISPLAY_INVALID_ARGUMENT;
fail:
    if (uuid) api->release(uuid);
    if (safe_area) api->release(safe_area);
    if (area) api->release(area);
    if (areas) api->release(areas);
    if (descriptor) api->release(descriptor);
    return result;
}

CLReceiverDisplayResult cl_lab_copy_validated_descriptor(
    const CLCFAPI *api, CLCFTypeRef primary_displays,
    const CLDisplayProfile *profile, const CLReceiverDisplayGeometry *geometry,
    int32_t fps, CLLabImmutableCopy copy_immutable, CLCFTypeRef *out_descriptor) {
    CLCFTypeRef draft = 0, snapshot;
    if (!out_descriptor) return CL_RECEIVER_DISPLAY_INVALID_ARGUMENT;
    *out_descriptor = 0;
    if (!primary_displays || !profile || !geometry || !copy_immutable ||
        profile->augmentation_policy != CL_INFO_AUGMENT_POLICY_LAB_OWNER_DESCRIPTOR)
        return CL_RECEIVER_DISPLAY_INVALID_ARGUMENT;
    const LabInputs input = {profile, *geometry, (unsigned)fps, 0, 0, 0};
    CLReceiverDisplayResult result = lab_create_descriptor(
        &input, api, primary_displays, &draft);
    if (result != CL_RECEIVER_DISPLAY_OK) return result;

    snapshot = copy_immutable(draft);
    if (snapshot == draft) {
        api->release(snapshot);
        snapshot = 0;
    }
    api->release(draft);
    if (!snapshot) return CL_RECEIVER_DISPLAY_INVALID_ARGUMENT;
    result = lab_validate_descriptor(&input, api, primary_displays, snapshot);
    if (result == CL_RECEIVER_DISPLAY_OK)
        *out_descriptor = snapshot;
    else
        api->release(snapshot);
    return result;
}

static int valid_geometry(const CLReceiverDisplayGeometry *geometry) {
    if (!geometry || geometry->physical_width_mm <= 0 ||
        geometry->physical_height_mm <= 0 || geometry->logical_width_px <= 0 ||
        geometry->logical_height_px <= 0 || geometry->presentation_x_px < 0 ||
        geometry->presentation_y_px < 0 ||
        geometry->presentation_width_px <= 0 ||
        geometry->presentation_height_px <= 0)
        return 0;
    if (geometry->presentation_x_px > geometry->logical_width_px ||
        geometry->presentation_y_px > geometry->logical_height_px)
        return 0;
    return geometry->presentation_width_px <=
               geometry->logical_width_px - geometry->presentation_x_px &&
           geometry->presentation_height_px <=
               geometry->logical_height_px - geometry->presentation_y_px;
}

static int geometry_equal(const CLReceiverDisplayGeometry *left,
                          const CLReceiverDisplayGeometry *right) {
    return left->physical_width_mm == right->physical_width_mm &&
           left->physical_height_mm == right->physical_height_mm &&
           left->logical_width_px == right->logical_width_px &&
           left->logical_height_px == right->logical_height_px &&
           left->presentation_x_px == right->presentation_x_px &&
           left->presentation_y_px == right->presentation_y_px &&
           left->presentation_width_px == right->presentation_width_px &&
           left->presentation_height_px == right->presentation_height_px;
}

static int owner_is_current(const CLReceiverDisplayState *state,
                            const CLInfoSessionView *owner,
                            uint64_t generation) {
    const CLInfoAugmentPolicy policy = state && state->profile
        ? state->profile->augmentation_policy : CL_INFO_AUGMENT_POLICY_DISABLED;
    return state && owner && state->receiver_initialized && generation != 0 &&
           state->generation == generation && owner->generation == generation &&
           owner->displays == state->primary_displays &&
           owner->profile == state->profile &&
           (policy == CL_INFO_AUGMENT_POLICY_OWNER_DESCRIPTOR_FACTORY ||
            policy == CL_INFO_AUGMENT_POLICY_LAB_OWNER_DESCRIPTOR) &&
           state->primary_owned_by_factory &&
           state->capabilities_initialized && state->geometry_initialized &&
           (state->supported_capabilities & CL_RECEIVER_CAP_ALT_SCREEN) &&
           (state->accepted_capabilities & CL_RECEIVER_CAP_ALT_SCREEN) &&
           state->lifecycle != CL_RECEIVER_DISPLAY_TERMINATED;
}

CLReceiverDisplayResult cl_receiver_display_state_init(
    CLReceiverDisplayState *state) {
    if (!state) return CL_RECEIVER_DISPLAY_INVALID_ARGUMENT;
    if (state->receiver_initialized || state->secondary_descriptor ||
        state->begin_in_progress || state->registration_in_progress ||
        state->advertisement_in_progress ||
        state->lifecycle == CL_RECEIVER_DISPLAY_PRIMARY_ONLY ||
        state->lifecycle == CL_RECEIVER_DISPLAY_CAPABILITIES_READY ||
        state->lifecycle == CL_RECEIVER_DISPLAY_SECONDARY_REGISTERED)
        return CL_RECEIVER_DISPLAY_INVALID_STATE;
    if (state->lifecycle == CL_RECEIVER_DISPLAY_TERMINATED)
        return CL_RECEIVER_DISPLAY_OK;
    if (state->lifecycle != CL_RECEIVER_DISPLAY_UNINITIALIZED)
        return CL_RECEIVER_DISPLAY_INVALID_STATE;
    state->generation = 0;
    state->primary_displays = 0;
    state->primary_descriptor = 0;
    state->secondary_descriptor = 0;
    state->profile = 0;
    state->secondary_geometry = (CLReceiverDisplayGeometry){0};
    state->primary_role = CL_RECEIVER_DISPLAY_ROLE_UNSPECIFIED;
    state->secondary_role = CL_RECEIVER_DISPLAY_ROLE_UNSPECIFIED;
    state->supported_capabilities = 0;
    state->accepted_capabilities = 0;
    state->primary_owned_by_factory = 1;
    state->receiver_initialized = 0;
    state->capabilities_initialized = 0;
    state->geometry_initialized = 0;
    state->lab_max_fps = 0;
    state->begin_in_progress = 0;
    state->registration_in_progress = 0;
    state->advertisement_in_progress = 0;
    state->registration_generation = 0;
    state->advertisement_generation = 0;
    state->deferred_release_descriptor = 0;
    return CL_RECEIVER_DISPLAY_OK;
}

CLReceiverDisplayResult cl_receiver_display_begin_session(
    CLReceiverDisplayState *state, const CLCFAPI *api, uint64_t generation,
    CLCFTypeRef primary_displays, CLCFTypeRef primary_descriptor,
    const CLDisplayProfile *profile) {
    CLCFIndex index, count;
    int primary_found = 0;
    CLReceiverDisplayLifecycle initial_lifecycle;
    uint64_t initial_generation;
#define BEGIN_FAIL(code) do { state->begin_in_progress = 0; return (code); } while (0)
    if (!state || !api || !api->is_array || !api->is_dictionary ||
        !api->array_get_count || !api->array_get_value_at_index ||
        generation == 0 || !primary_displays || !primary_descriptor ||
        !profile)
        return CL_RECEIVER_DISPLAY_INVALID_ARGUMENT;
    if (state->receiver_initialized || state->secondary_descriptor ||
        state->begin_in_progress || state->registration_in_progress ||
        state->advertisement_in_progress ||
        (state->lifecycle != CL_RECEIVER_DISPLAY_UNINITIALIZED &&
         state->lifecycle != CL_RECEIVER_DISPLAY_TERMINATED))
        return CL_RECEIVER_DISPLAY_INVALID_STATE;
    if (state->lifecycle == CL_RECEIVER_DISPLAY_TERMINATED &&
        generation <= state->generation)
        return CL_RECEIVER_DISPLAY_STALE_GENERATION;
    initial_lifecycle = state->lifecycle;
    initial_generation = state->generation;
    state->begin_in_progress = 1;
    if (!api->is_array(primary_displays)) BEGIN_FAIL(CL_RECEIVER_DISPLAY_INVALID_ARGUMENT);
    if (!state->begin_in_progress || state->lifecycle != initial_lifecycle ||
        state->generation != initial_generation)
        BEGIN_FAIL(CL_RECEIVER_DISPLAY_STALE_GENERATION);
    count = api->array_get_count(primary_displays);
    if (!state->begin_in_progress || state->lifecycle != initial_lifecycle ||
        state->generation != initial_generation)
        BEGIN_FAIL(CL_RECEIVER_DISPLAY_STALE_GENERATION);
    if (count < 1 || count > CL_INFO_MAX_EXISTING_DISPLAYS)
        BEGIN_FAIL(CL_RECEIVER_DISPLAY_INVALID_ARGUMENT);
    for (index = 0; index < count; ++index) {
        CLCFTypeRef descriptor = api->array_get_value_at_index(
            primary_displays, index);
        int is_dictionary;
        if (!state->begin_in_progress || state->lifecycle != initial_lifecycle ||
            state->generation != initial_generation)
            BEGIN_FAIL(CL_RECEIVER_DISPLAY_STALE_GENERATION);
        if (!descriptor) BEGIN_FAIL(CL_RECEIVER_DISPLAY_INVALID_ARGUMENT);
        is_dictionary = api->is_dictionary(descriptor);
        if (!state->begin_in_progress || state->lifecycle != initial_lifecycle ||
            state->generation != initial_generation)
            BEGIN_FAIL(CL_RECEIVER_DISPLAY_STALE_GENERATION);
        if (!is_dictionary) BEGIN_FAIL(CL_RECEIVER_DISPLAY_INVALID_ARGUMENT);
        if (descriptor == primary_descriptor) primary_found = 1;
    }
    if (!primary_found) BEGIN_FAIL(CL_RECEIVER_DISPLAY_INVALID_ARGUMENT);

    state->generation = generation;
    state->primary_displays = primary_displays;
    state->primary_descriptor = primary_descriptor;
    state->profile = profile;
    state->secondary_geometry = (CLReceiverDisplayGeometry){0};
    state->primary_role = CL_RECEIVER_DISPLAY_ROLE_FACTORY_PRIMARY;
    state->secondary_role = CL_RECEIVER_DISPLAY_ROLE_UNSPECIFIED;
    state->supported_capabilities = 0;
    state->accepted_capabilities = 0;
    state->lifecycle = CL_RECEIVER_DISPLAY_PRIMARY_ONLY;
    state->primary_owned_by_factory = 1;
    state->receiver_initialized = 1;
    state->capabilities_initialized = 0;
    state->geometry_initialized = 0;
    state->lab_max_fps = 0;
    state->begin_in_progress = 0;
    state->registration_in_progress = 0;
    state->registration_generation = 0;
    state->advertisement_in_progress = 0;
    state->advertisement_generation = 0;
    state->deferred_release_descriptor = 0;
#undef BEGIN_FAIL
    return CL_RECEIVER_DISPLAY_OK;
}

CLReceiverDisplayResult cl_receiver_display_set_capabilities(
    CLReceiverDisplayState *state, uint64_t generation,
    uint32_t supported, uint32_t accepted) {
    if (!state) return CL_RECEIVER_DISPLAY_INVALID_ARGUMENT;
    if (generation == 0 || state->generation != generation)
        return CL_RECEIVER_DISPLAY_STALE_GENERATION;
    if (!state->receiver_initialized ||
        (state->lifecycle != CL_RECEIVER_DISPLAY_PRIMARY_ONLY &&
         state->lifecycle != CL_RECEIVER_DISPLAY_CAPABILITIES_READY &&
         state->lifecycle != CL_RECEIVER_DISPLAY_SECONDARY_REGISTERED))
        return CL_RECEIVER_DISPLAY_INVALID_STATE;
    if ((supported | accepted) & ~CL_RECEIVER_KNOWN_CAPABILITIES)
        return CL_RECEIVER_DISPLAY_UNSUPPORTED;
    if (accepted & ~supported) return CL_RECEIVER_DISPLAY_UNSUPPORTED;
    if (state->capabilities_initialized && state->secondary_descriptor &&
        ((supported & ~state->supported_capabilities) ||
         (accepted & ~state->accepted_capabilities)))
        return CL_RECEIVER_DISPLAY_NOT_ACCEPTED;

    state->supported_capabilities = supported;
    state->accepted_capabilities = accepted;
    state->capabilities_initialized = 1;
    if (!state->secondary_descriptor)
        state->lifecycle = CL_RECEIVER_DISPLAY_CAPABILITIES_READY;
    return CL_RECEIVER_DISPLAY_OK;
}

CLReceiverDisplayResult cl_receiver_display_set_lab_max_fps(
    CLReceiverDisplayState *state, uint64_t generation, int32_t fps) {
    if (!state) return CL_RECEIVER_DISPLAY_INVALID_ARGUMENT;
    if (!generation || generation != state->generation)
        return CL_RECEIVER_DISPLAY_STALE_GENERATION;
    if (!state->receiver_initialized || !state->profile ||
        state->profile->augmentation_policy != CL_INFO_AUGMENT_POLICY_LAB_OWNER_DESCRIPTOR ||
        state->registration_in_progress || state->secondary_descriptor ||
        (state->lab_max_fps && state->lab_max_fps != fps))
        return CL_RECEIVER_DISPLAY_INVALID_STATE;
    if (fps < 1 || fps > 120) return CL_RECEIVER_DISPLAY_INVALID_GEOMETRY;
    state->lab_max_fps = (unsigned)fps;
    return CL_RECEIVER_DISPLAY_OK;
}

CLReceiverDisplayResult cl_receiver_display_set_geometry(
    CLReceiverDisplayState *state, uint64_t generation,
    const CLReceiverDisplayGeometry *geometry) {
    if (!state || !valid_geometry(geometry))
        return CL_RECEIVER_DISPLAY_INVALID_GEOMETRY;
    if (generation == 0 || state->generation != generation)
        return CL_RECEIVER_DISPLAY_STALE_GENERATION;
    if (!state->receiver_initialized || state->secondary_descriptor ||
        (state->lifecycle != CL_RECEIVER_DISPLAY_PRIMARY_ONLY &&
         state->lifecycle != CL_RECEIVER_DISPLAY_CAPABILITIES_READY))
        return CL_RECEIVER_DISPLAY_INVALID_STATE;
    if (state->profile &&
        state->profile->augmentation_policy == CL_INFO_AUGMENT_POLICY_LAB_OWNER_DESCRIPTOR &&
        !within_lab_limits(geometry))
        return CL_RECEIVER_DISPLAY_INVALID_GEOMETRY;
    if (state->geometry_initialized &&
        !geometry_equal(&state->secondary_geometry, geometry))
        return CL_RECEIVER_DISPLAY_INVALID_STATE;
    state->secondary_geometry = *geometry;
    state->geometry_initialized = 1;
    return CL_RECEIVER_DISPLAY_OK;
}

CLReceiverDisplayResult cl_receiver_display_register_secondary(
    CLReceiverDisplayState *state, const CLCFAPI *api,
    const CLInfoSessionView *owner, uint64_t generation,
    CLInfoOwnedDescriptorFactory create_owner_descriptor,
    CLInfoOwnedDescriptorValidator validate_owner_descriptor) {
    CLCFTypeRef descriptor = 0;
    CLInfoAugmentResult callback_result = CL_INFO_AUGMENT_INVALID_ARGUMENT;
    CLReceiverDisplayResult result = CL_RECEIVER_DISPLAY_INVALID_ARGUMENT;
    CLCFIndex index, count;
    int lab_factory;

    if (!state || !api || !owner || !api->is_array || !api->is_dictionary ||
        !api->array_get_count || !api->array_get_value_at_index || !api->release)
        return CL_RECEIVER_DISPLAY_INVALID_ARGUMENT;
    lab_factory = state->profile && state->profile->augmentation_policy ==
        CL_INFO_AUGMENT_POLICY_LAB_OWNER_DESCRIPTOR;
    if ((lab_factory && (create_owner_descriptor || validate_owner_descriptor)) ||
        (!lab_factory && (!create_owner_descriptor || !validate_owner_descriptor)))
        return CL_RECEIVER_DISPLAY_INVALID_ARGUMENT;
    if (!owner_is_current(state, owner, generation))
        return state->generation != generation || owner->generation != generation
            ? CL_RECEIVER_DISPLAY_STALE_GENERATION
            : CL_RECEIVER_DISPLAY_NOT_ACCEPTED;
    const LabInputs input = {state->profile, state->secondary_geometry,
                             state->lab_max_fps, state, owner, generation};
    if (state->secondary_descriptor ||
        state->lifecycle == CL_RECEIVER_DISPLAY_SECONDARY_REGISTERED) {
        if (!lab_factory || state->lifecycle != CL_RECEIVER_DISPLAY_SECONDARY_REGISTERED)
            return CL_RECEIVER_DISPLAY_DUPLICATE;
        if (state->registration_in_progress || state->advertisement_in_progress)
            return CL_RECEIVER_DISPLAY_INVALID_STATE;
        CLCFTypeRef borrowed = state->secondary_descriptor;
        cl_display_begin_borrow(state, generation);
        result = lab_validate_descriptor(&input, api, state->primary_displays, borrowed);
        cl_display_finish_borrow(state, api);
        if (!owner_is_current(state, owner, generation) ||
            state->secondary_descriptor != borrowed)
            result = CL_RECEIVER_DISPLAY_STALE_GENERATION;
        if (result != CL_RECEIVER_DISPLAY_OK)
            (void)cl_receiver_display_withdraw_secondary(state, api, generation);
        return result;
    }
    if (state->registration_in_progress || state->advertisement_in_progress)
        return CL_RECEIVER_DISPLAY_INVALID_STATE;
    if (state->lifecycle != CL_RECEIVER_DISPLAY_PRIMARY_ONLY &&
        state->lifecycle != CL_RECEIVER_DISPLAY_CAPABILITIES_READY)
        return CL_RECEIVER_DISPLAY_INVALID_STATE;

    state->registration_in_progress = 1;
    state->registration_generation = generation;
    count = api->array_get_count(state->primary_displays);
    if (!owner_is_current(state, owner, generation)) {
        result = CL_RECEIVER_DISPLAY_STALE_GENERATION;
        goto done;
    }
    if (count < 1 || count > CL_INFO_MAX_EXISTING_DISPLAYS) goto done;
    for (index = 0; index < count; ++index) {
        CLCFTypeRef item = api->array_get_value_at_index(
            state->primary_displays, index);
        int is_dictionary;
        if (!owner_is_current(state, owner, generation)) {
            result = CL_RECEIVER_DISPLAY_STALE_GENERATION;
            goto done;
        }
        if (!item) goto done;
        is_dictionary = api->is_dictionary(item);
        if (!owner_is_current(state, owner, generation)) {
            result = CL_RECEIVER_DISPLAY_STALE_GENERATION;
            goto done;
        }
        if (!is_dictionary) goto done;
        if (item == state->primary_descriptor)
            break;
    }
    if (index == count) goto done;

    if (lab_factory) {
        result = lab_validate_descriptor(&input, api, state->primary_displays, 0);
        if (result != CL_RECEIVER_DISPLAY_OK) goto done;
    } else {
        callback_result = validate_owner_descriptor(owner, generation,
                                                     state->primary_displays, 0);
    }
    if (!owner_is_current(state, owner, generation)) {
        result = CL_RECEIVER_DISPLAY_STALE_GENERATION;
        goto done;
    }
    if (!lab_factory && callback_result != CL_INFO_AUGMENT_OK) {
        result = callback_result == CL_INFO_AUGMENT_CAPABILITY_NOT_ACCEPTED
            ? CL_RECEIVER_DISPLAY_NOT_ACCEPTED : CL_RECEIVER_DISPLAY_INVALID_ARGUMENT;
        goto done;
    }

    if (!state->geometry_initialized ||
        !valid_geometry(&state->secondary_geometry))
        { result = CL_RECEIVER_DISPLAY_INVALID_GEOMETRY; goto done; }
    if (lab_factory) {
        result = lab_create_descriptor(&input, api, state->primary_displays, &descriptor);
        if (result != CL_RECEIVER_DISPLAY_OK) goto done;
    } else {
        callback_result = create_owner_descriptor(owner, generation,
                                                  state->primary_displays, &descriptor);
    }
    if (!owner_is_current(state, owner, generation)) {
        result = CL_RECEIVER_DISPLAY_STALE_GENERATION;
        goto done;
    }
    if (!lab_factory && (callback_result != CL_INFO_AUGMENT_OK || !descriptor)) {
        result = callback_result == CL_INFO_AUGMENT_CAPABILITY_NOT_ACCEPTED
            ? CL_RECEIVER_DISPLAY_NOT_ACCEPTED : CL_RECEIVER_DISPLAY_INVALID_ARGUMENT;
        goto done;
    }
    if (lab_factory && !descriptor) {
        result = CL_RECEIVER_DISPLAY_INVALID_ARGUMENT;
        goto done;
    }
    if (!owner_is_current(state, owner, generation)) {
        result = CL_RECEIVER_DISPLAY_STALE_GENERATION;
        goto done;
    }
    {
        int is_dictionary = api->is_dictionary(descriptor);
        if (!owner_is_current(state, owner, generation)) {
            result = CL_RECEIVER_DISPLAY_STALE_GENERATION;
            goto done;
        }
        if (!is_dictionary) {
            result = CL_RECEIVER_DISPLAY_INVALID_ARGUMENT;
            goto done;
        }
    }
    for (index = 0; index < count; ++index) {
        CLCFTypeRef item = api->array_get_value_at_index(
            state->primary_displays, index);
        if (!owner_is_current(state, owner, generation)) {
            result = CL_RECEIVER_DISPLAY_STALE_GENERATION;
            goto done;
        }
        if (descriptor == item) {
            result = CL_RECEIVER_DISPLAY_DUPLICATE;
            goto done;
        }
    }
    if (!valid_geometry(&state->secondary_geometry)) {
        result = CL_RECEIVER_DISPLAY_INVALID_GEOMETRY;
        goto done;
    }
    if (lab_factory) {
        result = lab_validate_descriptor(&input, api, state->primary_displays, descriptor);
        if (result != CL_RECEIVER_DISPLAY_OK) goto done;
    } else {
        callback_result = validate_owner_descriptor(owner, generation,
                                                     state->primary_displays, descriptor);
    }
    if (!owner_is_current(state, owner, generation)) {
        result = CL_RECEIVER_DISPLAY_STALE_GENERATION;
        goto done;
    }
    if (!lab_factory && callback_result != CL_INFO_AUGMENT_OK) {
        result = callback_result == CL_INFO_AUGMENT_CAPABILITY_NOT_ACCEPTED
            ? CL_RECEIVER_DISPLAY_NOT_ACCEPTED : CL_RECEIVER_DISPLAY_INVALID_ARGUMENT;
        goto done;
    }
    if (!valid_geometry(&state->secondary_geometry)) {
        result = CL_RECEIVER_DISPLAY_INVALID_GEOMETRY;
        goto done;
    }

    state->secondary_descriptor = descriptor;
    state->secondary_role = CL_RECEIVER_DISPLAY_ROLE_INDEPENDENT_NAVIGATION;
    descriptor = 0;
    state->lifecycle = CL_RECEIVER_DISPLAY_SECONDARY_REGISTERED;
    result = CL_RECEIVER_DISPLAY_OK;

done:
    if (descriptor) api->release(descriptor);
    if (state->registration_in_progress &&
        state->registration_generation == generation) {
        state->registration_in_progress = 0;
        state->registration_generation = 0;
    }
    return result;
}

CLReceiverDisplayResult cl_receiver_display_withdraw_secondary(
    CLReceiverDisplayState *state, const CLCFAPI *api, uint64_t generation) {
    CLCFTypeRef owned;
    if (!state || !api || !api->release)
        return CL_RECEIVER_DISPLAY_INVALID_ARGUMENT;
    if (generation == 0 || state->generation != generation)
        return CL_RECEIVER_DISPLAY_STALE_GENERATION;
    if (!state->receiver_initialized ||
        state->lifecycle == CL_RECEIVER_DISPLAY_TERMINATED)
        return CL_RECEIVER_DISPLAY_INVALID_STATE;
    if (state->registration_in_progress) return CL_RECEIVER_DISPLAY_INVALID_STATE;
    owned = state->secondary_descriptor;
    state->secondary_descriptor = 0;
    state->secondary_role = CL_RECEIVER_DISPLAY_ROLE_UNSPECIFIED;
    state->lifecycle = state->accepted_capabilities || state->supported_capabilities
        ? CL_RECEIVER_DISPLAY_CAPABILITIES_READY
        : CL_RECEIVER_DISPLAY_PRIMARY_ONLY;
    if (owned && state->advertisement_in_progress &&
        state->advertisement_generation == generation) {
        state->deferred_release_descriptor = owned;
    } else if (owned) {
        api->release(owned);
    }
    return CL_RECEIVER_DISPLAY_OK;
}

CLReceiverDisplayResult cl_receiver_display_end_session(
    CLReceiverDisplayState *state, const CLCFAPI *api, uint64_t generation) {
    CLCFTypeRef owned;
    if (!state || !api || !api->release)
        return CL_RECEIVER_DISPLAY_INVALID_ARGUMENT;
    if (generation == 0 || state->generation != generation)
        return CL_RECEIVER_DISPLAY_STALE_GENERATION;
    if (!state->receiver_initialized)
        return CL_RECEIVER_DISPLAY_INVALID_STATE;
    owned = state->secondary_descriptor;
    if (owned && state->advertisement_in_progress &&
        state->advertisement_generation == generation) {
        if (state->deferred_release_descriptor)
            return CL_RECEIVER_DISPLAY_INVALID_STATE;
        state->deferred_release_descriptor = owned;
        owned = 0;
    }
    state->secondary_descriptor = 0;
    state->primary_role = CL_RECEIVER_DISPLAY_ROLE_UNSPECIFIED;
    state->secondary_role = CL_RECEIVER_DISPLAY_ROLE_UNSPECIFIED;
    state->primary_displays = 0;
    state->primary_descriptor = 0;
    state->profile = 0;
    state->secondary_geometry = (CLReceiverDisplayGeometry){0};
    state->geometry_initialized = 0;
    state->lab_max_fps = 0;
    state->capabilities_initialized = 0;
    state->supported_capabilities = 0;
    state->accepted_capabilities = 0;
    state->receiver_initialized = 0;
    state->lifecycle = CL_RECEIVER_DISPLAY_TERMINATED;
    if (owned) api->release(owned);
    return CL_RECEIVER_DISPLAY_OK;
}
