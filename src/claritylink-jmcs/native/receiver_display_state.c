#include "receiver_display_state.h"

#define CL_RECEIVER_KNOWN_CAPABILITIES CL_RECEIVER_CAP_ALT_SCREEN

static int valid_geometry(const CLReceiverDisplayGeometry *geometry);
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

static int lab_api_is_complete(const CLCFAPI *api,
                               const CLReceiverDisplayState *state) {
    const CLDisplayProfile *profile = state ? state->profile : 0;
    return api && profile && api->dictionary_create_mutable &&
           api->dictionary_set_value && api->dictionary_get_value &&
           api->is_array && api->is_dictionary && api->uuid_equal &&
           api->array_get_count && api->array_get_value_at_index &&
           api->string_create_utf8 && api->number_create_i64 && api->equal &&
           api->is_type111 && api->dictionary_callbacks_are_verified_retaining &&
           api->release && profile->dictionary_key_callbacks &&
           profile->dictionary_value_callbacks &&
           api->dictionary_callbacks_are_verified_retaining(
               profile->dictionary_key_callbacks,
               profile->dictionary_value_callbacks);
}

/* This four-field profile is a comparative lab schema. It is not the Honda
 * receiver's descriptor contract; the prefix is intentionally kept out of the
 * policy name and docs must preserve this boundary. */
static CLReceiverDisplayResult lab_validate_descriptor(
    const CLReceiverDisplayState *state, const CLCFAPI *api,
    const CLInfoSessionView *owner, uint64_t generation,
    CLCFTypeRef primary_displays, CLCFTypeRef descriptor) {
    static const char *const field_names[] = {
        "type", "uuid", "widthPixels", "heightPixels"
    };
    CLCFTypeRef keys[4] = {0}, expected[4] = {0};
    CLCFIndex count, i;
    CLReceiverDisplayResult result = CL_RECEIVER_DISPLAY_INVALID_ARGUMENT;

    if (!owner_is_current(state, owner, generation) ||
        state->primary_displays != primary_displays)
        return CL_RECEIVER_DISPLAY_STALE_GENERATION;
    if (!state->geometry_initialized || !valid_geometry(&state->secondary_geometry))
        return CL_RECEIVER_DISPLAY_INVALID_GEOMETRY;
    if (!lab_api_is_complete(api, state) ||
        !cl_info_uuid_is_canonical(state->profile->uuid) ||
        !primary_displays || !api->is_array(primary_displays))
        return CL_RECEIVER_DISPLAY_INVALID_ARGUMENT;

    count = api->array_get_count(primary_displays);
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
    expected[1] = api->string_create_utf8(state->profile->uuid);
    expected[2] = api->number_create_i64(state->secondary_geometry.logical_width_px);
    expected[3] = api->number_create_i64(state->secondary_geometry.logical_height_px);
    if (!expected[0] || !expected[1] || !expected[2] || !expected[3])
        goto done;

    for (i = 0; i < count; ++i) {
        CLCFTypeRef primary = api->array_get_value_at_index(primary_displays, i);
        CLCFTypeRef primary_uuid = api->dictionary_get_value(primary, keys[1]);
        CLCFTypeRef primary_type = api->dictionary_get_value(primary, keys[0]);
        if ((primary_uuid && api->uuid_equal(primary_uuid, state->profile->uuid)) ||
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
    result = CL_RECEIVER_DISPLAY_OK;

done:
    lab_release_values(api, keys, expected, 4);
    return result;
}

static CLReceiverDisplayResult lab_create_descriptor(
    CLReceiverDisplayState *state, const CLCFAPI *api,
    const CLInfoSessionView *owner, uint64_t generation,
    CLCFTypeRef primary_displays, CLCFTypeRef *out_descriptor) {
    static const char *const field_names[] = {
        "type", "uuid", "widthPixels", "heightPixels"
    };
    CLCFTypeRef keys[4] = {0}, values[4] = {0};
    CLCFMutableDictionaryRef descriptor = 0;
    size_t i;
    CLReceiverDisplayResult result;

    if (out_descriptor) *out_descriptor = 0;
    if (!out_descriptor) return CL_RECEIVER_DISPLAY_INVALID_ARGUMENT;
    result = lab_validate_descriptor(state, api, owner, generation,
                                     primary_displays, 0);
    if (result != CL_RECEIVER_DISPLAY_OK) return result;
    for (i = 0; i < 4; ++i) {
        keys[i] = api->string_create_utf8(field_names[i]);
        if (!keys[i]) goto allocation_failed;
    }
    values[0] = api->number_create_i64(111);
    values[1] = api->string_create_utf8(state->profile->uuid);
    values[2] = api->number_create_i64(state->secondary_geometry.logical_width_px);
    values[3] = api->number_create_i64(state->secondary_geometry.logical_height_px);
    if (!values[0] || !values[1] || !values[2] || !values[3])
        goto allocation_failed;
    descriptor = api->dictionary_create_mutable(
        4, state->profile->dictionary_key_callbacks,
        state->profile->dictionary_value_callbacks);
    if (!descriptor) goto allocation_failed;
    for (i = 0; i < 4; ++i) {
        api->dictionary_set_value(descriptor, keys[i], values[i]);
        if (!api->equal(api->dictionary_get_value(descriptor, keys[i]), values[i])) {
            result = CL_RECEIVER_DISPLAY_INVALID_ARGUMENT;
            goto fail;
        }
    }
    lab_release_values(api, keys, values, 4);
    *out_descriptor = descriptor;
    return CL_RECEIVER_DISPLAY_OK;

allocation_failed:
    result = CL_RECEIVER_DISPLAY_INVALID_ARGUMENT;
fail:
    lab_release_values(api, keys, values, 4);
    if (descriptor) api->release(descriptor);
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
    if (state->secondary_descriptor ||
        state->lifecycle == CL_RECEIVER_DISPLAY_SECONDARY_REGISTERED) {
        if (!lab_factory || state->lifecycle != CL_RECEIVER_DISPLAY_SECONDARY_REGISTERED)
            return CL_RECEIVER_DISPLAY_DUPLICATE;
        if (state->registration_in_progress || state->advertisement_in_progress)
            return CL_RECEIVER_DISPLAY_INVALID_STATE;
        result = lab_validate_descriptor(state, api, owner, generation,
                                         state->primary_displays,
                                         state->secondary_descriptor);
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
        result = lab_validate_descriptor(state, api, owner, generation,
                                          state->primary_displays, 0);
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
        result = lab_create_descriptor(state, api, owner, generation,
                                       state->primary_displays, &descriptor);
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
        result = lab_validate_descriptor(state, api, owner, generation,
                                         state->primary_displays, descriptor);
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
    state->capabilities_initialized = 0;
    state->supported_capabilities = 0;
    state->accepted_capabilities = 0;
    state->receiver_initialized = 0;
    state->lifecycle = CL_RECEIVER_DISPLAY_TERMINATED;
    if (owned) api->release(owned);
    return CL_RECEIVER_DISPLAY_OK;
}
