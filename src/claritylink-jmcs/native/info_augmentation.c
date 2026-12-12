#include "info_augmentation.h"

static int has_uuid_shape(const char *value) {
    size_t i;
    if (!value) return 0;
    for (i = 0; i < 36; ++i)
        if (value[i] == '\0') return 0;
    if (value[36] != '\0') return 0;
    for (i = 0; i < 36; ++i) {
        const char c = value[i];
        if (i == 8 || i == 13 || i == 18 || i == 23) {
            if (c != '-') return 0;
        } else if (!((c >= '0' && c <= '9') ||
                     (c >= 'a' && c <= 'f'))) {
            return 0;
        }
    }
    /* A valid version nibble is already nonzero; nil UUIDs fail this check. */
    return value[14] >= '1' && value[14] <= '8' &&
           (value[19] == '8' || value[19] == '9' ||
            value[19] == 'a' || value[19] == 'b');
}

static int api_is_complete(const CLCFAPI *api) {
    return api && api->dictionary_create_mutable &&
           api->dictionary_set_value && api->dictionary_get_value &&
           api->is_array && api->is_dictionary && api->uuid_equal &&
           api->array_get_count && api->array_get_value_at_index &&
           api->array_create_mutable &&
           api->array_append_value &&
           api->string_create_utf8 && api->number_create_i64 && api->equal &&
           api->is_type111 &&
           api->dictionary_callbacks_are_verified_retaining &&
           api->array_callbacks_are_verified_retaining && api->release;
}

static CLInfoAugmentResult require_accepted_alt_screen(
    const CLDisplayProfile *profile) {
    if (!profile) return CL_INFO_AUGMENT_INVALID_ARGUMENT;
    if (profile->capability_state == CL_INFO_CAPABILITY_UNNEGOTIATED)
        return CL_INFO_AUGMENT_CAPABILITY_NOT_ACCEPTED;
    if (profile->capability_state != CL_INFO_CAPABILITY_ALT_SCREEN_ACCEPTED)
        return CL_INFO_AUGMENT_INVALID_ARGUMENT;
    return CL_INFO_AUGMENT_OK;
}

static int owner_copy_state_is_current(const CLInfoSessionView *owner,
                                       uint64_t generation,
                                       CLCFTypeRef primary_displays,
                                       const CLDisplayProfile *profile) {
    return owner && profile && owner->generation == generation &&
           owner->displays == primary_displays && owner->profile == profile &&
           profile->augmentation_policy ==
               CL_INFO_AUGMENT_POLICY_SYNTHETIC_TYPE111 &&
           profile->capability_state == CL_INFO_CAPABILITY_ALT_SCREEN_ACCEPTED;
}

static int api_supports_owner_copy(const CLCFAPI *api) {
    return api && api->is_array && api->is_dictionary &&
           api->array_get_count && api->array_get_value_at_index &&
           api->array_create_mutable && api->array_append_value &&
           api->array_callbacks_are_verified_retaining && api->release;
}

static void release_if(const CLCFAPI *api, CLCFTypeRef value) {
    if (value) api->release(value);
}

static CLInfoAugmentResult create_candidate(
    const CLCFAPI *api, CLCFTypeRef existing_displays,
    const CLDisplayProfile *profile, CLCFIndex minimum_display_count,
    CLCFIndex *out_count,
    CLCFMutableDictionaryRef *out_descriptor) {
    static const char type_key_text[] = "type";
    static const char uuid_key_text[] = "uuid";
    CLCFTypeRef type_key = 0, uuid_key = 0, uuid_value = 0, type_value = 0;
    CLCFMutableDictionaryRef candidate = 0;
    CLCFTypeRef inserted_type, inserted_uuid;
    CLCFIndex i, count;

    if (out_descriptor) *out_descriptor = 0;
    if (!out_descriptor || !profile) return CL_INFO_AUGMENT_INVALID_ARGUMENT;
    if (profile->augmentation_policy == CL_INFO_AUGMENT_POLICY_DISABLED)
        return CL_INFO_AUGMENT_DISABLED;
    if (profile->augmentation_policy !=
            CL_INFO_AUGMENT_POLICY_SYNTHETIC_TYPE111)
        return CL_INFO_AUGMENT_INVALID_ARGUMENT;
    if (!api_is_complete(api) || !existing_displays ||
        !profile->dictionary_key_callbacks ||
        !profile->dictionary_value_callbacks ||
        !api->dictionary_callbacks_are_verified_retaining(
            profile->dictionary_key_callbacks, profile->dictionary_value_callbacks))
        return CL_INFO_AUGMENT_INVALID_ARGUMENT;
    if (!api->is_array(existing_displays))
        return CL_INFO_AUGMENT_INVALID_ARGUMENT;
    count = api->array_get_count(existing_displays);
    if (count < minimum_display_count || count > CL_INFO_MAX_EXISTING_DISPLAYS)
        return CL_INFO_AUGMENT_INVALID_ARGUMENT;
    if (!has_uuid_shape(profile->uuid)) return CL_INFO_AUGMENT_INVALID_UUID;

    type_key = api->string_create_utf8(type_key_text);
    uuid_key = api->string_create_utf8(uuid_key_text);
    uuid_value = api->string_create_utf8(profile->uuid);
    type_value = api->number_create_i64(111);
    if (!type_key || !uuid_key || !uuid_value || !type_value) {
        release_if(api, type_key);
        release_if(api, uuid_key);
        release_if(api, uuid_value);
        release_if(api, type_value);
        return CL_INFO_AUGMENT_ALLOCATION_FAILED;
    }

    for (i = 0; i < count; ++i) {
        CLCFTypeRef descriptor = api->array_get_value_at_index(existing_displays, i);
        CLCFTypeRef existing_uuid;
        CLCFTypeRef existing_type;
        if (!descriptor || !api->is_dictionary(descriptor)) {
            release_if(api, type_key);
            release_if(api, uuid_key);
            release_if(api, uuid_value);
            release_if(api, type_value);
            return CL_INFO_AUGMENT_INVALID_ARGUMENT;
        }
        existing_uuid = api->dictionary_get_value(descriptor, uuid_key);
        existing_type = api->dictionary_get_value(descriptor, type_key);
        if ((existing_uuid && api->uuid_equal(existing_uuid, profile->uuid)) ||
            (existing_type && api->is_type111(existing_type))) {
            release_if(api, type_key);
            release_if(api, uuid_key);
            release_if(api, uuid_value);
            release_if(api, type_value);
            return CL_INFO_AUGMENT_DUPLICATE_AUXILIARY;
        }
    }

    candidate = api->dictionary_create_mutable(
        2, profile->dictionary_key_callbacks,
        profile->dictionary_value_callbacks);
    if (!candidate) {
        release_if(api, type_key);
        release_if(api, uuid_key);
        release_if(api, uuid_value);
        release_if(api, type_value);
        return CL_INFO_AUGMENT_ALLOCATION_FAILED;
    }

    api->dictionary_set_value(candidate, type_key, type_value);
    api->dictionary_set_value(candidate, uuid_key, uuid_value);
    inserted_type = api->dictionary_get_value(candidate, type_key);
    inserted_uuid = api->dictionary_get_value(candidate, uuid_key);
    if (!inserted_type || !inserted_uuid ||
        !api->equal(inserted_type, type_value) ||
        !api->equal(inserted_uuid, uuid_value)) {
        api->release(candidate);
        release_if(api, type_key);
        release_if(api, uuid_key);
        release_if(api, uuid_value);
        release_if(api, type_value);
        return CL_INFO_AUGMENT_DICTIONARY_FAILED;
    }
    release_if(api, type_key);
    release_if(api, uuid_key);
    release_if(api, uuid_value);
    release_if(api, type_value);
    *out_descriptor = candidate;
    if (out_count) *out_count = count;
    return CL_INFO_AUGMENT_OK;
}

CLInfoAugmentResult cl_info_create_type111_candidate(
    const CLCFAPI *api, CLCFTypeRef existing_displays,
    const CLDisplayProfile *profile, CLCFMutableDictionaryRef *out_descriptor) {
    return create_candidate(api, existing_displays, profile, 0, 0, out_descriptor);
}

CLInfoAugmentResult cl_info_create_augmented_displays(
    const CLCFAPI *api, CLCFTypeRef factory_displays,
    const CLDisplayProfile *profile, void **out_augmented_displays) {
    CLCFMutableDictionaryRef candidate = 0;
    void *augmented = 0;
    CLInfoAugmentResult result;
    CLCFIndex i, count;
    if (out_augmented_displays) *out_augmented_displays = 0;
    if (!profile) return CL_INFO_AUGMENT_INVALID_ARGUMENT;
    if (profile->augmentation_policy == CL_INFO_AUGMENT_POLICY_DISABLED)
        return CL_INFO_AUGMENT_DISABLED;
    if (profile->augmentation_policy !=
            CL_INFO_AUGMENT_POLICY_SYNTHETIC_TYPE111)
        return CL_INFO_AUGMENT_INVALID_ARGUMENT;
    result = require_accepted_alt_screen(profile);
    if (result != CL_INFO_AUGMENT_OK) return result;
    if (!api || !factory_displays || !profile->array_callbacks ||
        !out_augmented_displays || !api->array_callbacks_are_verified_retaining ||
        !api->array_callbacks_are_verified_retaining(profile->array_callbacks))
        return CL_INFO_AUGMENT_INVALID_ARGUMENT;
    result = create_candidate(api, factory_displays, profile, 1, &count, &candidate);
    if (result != CL_INFO_AUGMENT_OK) return result;
    augmented = api->array_create_mutable(count + 1,
                                          profile->array_callbacks);
    if (!augmented) {
        api->release(candidate);
        return CL_INFO_AUGMENT_ALLOCATION_FAILED;
    }
    for (i = 0; i < count; ++i) {
        CLCFTypeRef descriptor = api->array_get_value_at_index(factory_displays, i);
        if (!api->array_append_value(augmented, descriptor)) {
            api->release(augmented);
            api->release(candidate);
            return CL_INFO_AUGMENT_APPEND_FAILED;
        }
    }
    if (!api->array_append_value(augmented, candidate)) {
        api->release(augmented);
        api->release(candidate);
        return CL_INFO_AUGMENT_APPEND_FAILED;
    }
    api->release(candidate);
    *out_augmented_displays = augmented;
    return CL_INFO_AUGMENT_OK;
}

CLInfoAugmentResult cl_info_copy_session_displays(
    const CLCFAPI *api, const CLInfoSessionView *owner,
    uint64_t generation, CLCFTypeRef request_displays, void **out_displays) {
    const CLDisplayProfile *profile;
    CLInfoAugmentResult result;
    void *candidate = 0;
    if (!out_displays) return CL_INFO_AUGMENT_INVALID_ARGUMENT;
    *out_displays = 0;
    if (!owner || !request_displays) return CL_INFO_AUGMENT_INVALID_ARGUMENT;
    if (!generation || owner->generation != generation ||
        owner->displays != request_displays)
        return CL_INFO_AUGMENT_STALE_SESSION;
    profile = owner->profile;
    result = cl_info_create_augmented_displays(
        api, request_displays, profile, &candidate);
    if (result != CL_INFO_AUGMENT_OK) return result;

    /* A callback may have withdrawn the offer during construction. */
    if (owner->generation != generation || owner->displays != request_displays ||
        owner->profile != profile) {
        api->release(candidate);
        return CL_INFO_AUGMENT_STALE_SESSION;
    }
    *out_displays = candidate;
    return CL_INFO_AUGMENT_OK;
}

CLInfoAugmentResult cl_info_copy_session_displays_with_owner_descriptor(
    const CLCFAPI *api, const CLInfoSessionView *owner,
    uint64_t generation, CLCFTypeRef request_displays,
    CLInfoOwnedDescriptorFactory create_owner_descriptor,
    CLInfoOwnedDescriptorValidator validate_owner_descriptor,
    void **out_displays) {
    const CLDisplayProfile *profile;
    CLCFIndex i, count;
    CLCFTypeRef primary_descriptor;
    CLCFTypeRef secondary_descriptor = 0;
    void *candidate = 0;
    CLInfoAugmentResult result;
    if (!out_displays) return CL_INFO_AUGMENT_INVALID_ARGUMENT;
    *out_displays = 0;
    if (!owner || !request_displays || !create_owner_descriptor ||
        !validate_owner_descriptor)
        return CL_INFO_AUGMENT_INVALID_ARGUMENT;
    if (!generation || owner->generation != generation ||
        owner->displays != request_displays)
        return CL_INFO_AUGMENT_STALE_SESSION;
    profile = owner->profile;
    if (!profile) return CL_INFO_AUGMENT_INVALID_ARGUMENT;
    if (profile->augmentation_policy == CL_INFO_AUGMENT_POLICY_DISABLED)
        return CL_INFO_AUGMENT_DISABLED;
    if (profile->augmentation_policy != CL_INFO_AUGMENT_POLICY_SYNTHETIC_TYPE111)
        return CL_INFO_AUGMENT_INVALID_ARGUMENT;
    result = require_accepted_alt_screen(profile);
    if (result != CL_INFO_AUGMENT_OK) return result;
    if (!api_supports_owner_copy(api) || !api->is_array(request_displays) ||
        !profile->array_callbacks ||
        !api->array_callbacks_are_verified_retaining(profile->array_callbacks))
        return CL_INFO_AUGMENT_INVALID_ARGUMENT;
    count = api->array_get_count(request_displays);
    if (count < 1 || count > CL_INFO_MAX_EXISTING_DISPLAYS)
        return CL_INFO_AUGMENT_INVALID_ARGUMENT;
    for (i = 0; i < count; ++i) {
        primary_descriptor = api->array_get_value_at_index(request_displays, i);
        if (!primary_descriptor || !api->is_dictionary(primary_descriptor))
            return CL_INFO_AUGMENT_INVALID_ARGUMENT;
    }
    /* The owner must establish that this exact generation is still eligible
     * before the factory is allowed to construct its descriptor. */
    result = validate_owner_descriptor(owner, generation, request_displays,
                                       0);
    if (result != CL_INFO_AUGMENT_OK) return result;
    if (!owner_copy_state_is_current(owner, generation, request_displays, profile))
        return CL_INFO_AUGMENT_STALE_SESSION;
    result = create_owner_descriptor(owner, generation, request_displays,
                                     &secondary_descriptor);
    if (result != CL_INFO_AUGMENT_OK) {
        if (secondary_descriptor) api->release(secondary_descriptor);
        return result;
    }
    if (!secondary_descriptor) return CL_INFO_AUGMENT_INVALID_ARGUMENT;
    if (!owner_copy_state_is_current(owner, generation, request_displays, profile)) {
        api->release(secondary_descriptor);
        return CL_INFO_AUGMENT_STALE_SESSION;
    }
    if (!api->is_dictionary(secondary_descriptor)) {
        api->release(secondary_descriptor);
        return CL_INFO_AUGMENT_INVALID_ARGUMENT;
    }
    for (i = 0; i < count; ++i) {
        primary_descriptor = api->array_get_value_at_index(request_displays, i);
        if (primary_descriptor == secondary_descriptor) {
            api->release(secondary_descriptor);
            return CL_INFO_AUGMENT_DUPLICATE_AUXILIARY;
        }
    }
    result = validate_owner_descriptor(owner, generation, request_displays,
                                       secondary_descriptor);
    if (result != CL_INFO_AUGMENT_OK) {
        api->release(secondary_descriptor);
        return result;
    }
    if (!owner_copy_state_is_current(owner, generation, request_displays, profile)) {
        api->release(secondary_descriptor);
        return CL_INFO_AUGMENT_STALE_SESSION;
    }
    candidate = api->array_create_mutable(count + 1, profile->array_callbacks);
    if (!candidate) {
        api->release(secondary_descriptor);
        return CL_INFO_AUGMENT_ALLOCATION_FAILED;
    }
    for (i = 0; i < count; ++i) {
        primary_descriptor = api->array_get_value_at_index(request_displays, i);
        if (!api->array_append_value(candidate, primary_descriptor)) {
            api->release(candidate);
            api->release(secondary_descriptor);
            return CL_INFO_AUGMENT_APPEND_FAILED;
        }
    }
    if (!api->array_append_value(candidate, secondary_descriptor)) {
        api->release(candidate);
        api->release(secondary_descriptor);
        return CL_INFO_AUGMENT_APPEND_FAILED;
    }
    api->release(secondary_descriptor);
    if (!owner_copy_state_is_current(owner, generation, request_displays, profile)) {
        api->release(candidate);
        return CL_INFO_AUGMENT_STALE_SESSION;
    }
    result = validate_owner_descriptor(owner, generation, request_displays,
                                       secondary_descriptor);
    if (result != CL_INFO_AUGMENT_OK) {
        api->release(candidate);
        return result;
    }
    if (!owner_copy_state_is_current(owner, generation, request_displays, profile)) {
        api->release(candidate);
        return CL_INFO_AUGMENT_STALE_SESSION;
    }
    *out_displays = candidate;
    return CL_INFO_AUGMENT_OK;
}

CLInfoAugmentResult cl_info_augment_server_info(
    const CLCFAPI *api, CLCFTypeRef mutable_server_info,
    const CLDisplayProfile *profile) {
    static const char displays_key_text[] = "displays";
    CLCFTypeRef displays_key = 0;
    CLCFTypeRef displays = 0;
    void *augmented_displays = 0;
    void *original_displays_hold = 0;
    CLCFTypeRef installed_displays = 0;
    CLInfoAugmentResult result;

    if (!profile) return CL_INFO_AUGMENT_INVALID_ARGUMENT;
    if (profile->augmentation_policy == CL_INFO_AUGMENT_POLICY_DISABLED)
        return CL_INFO_AUGMENT_DISABLED;
    if (profile->augmentation_policy !=
            CL_INFO_AUGMENT_POLICY_SYNTHETIC_TYPE111)
        return CL_INFO_AUGMENT_INVALID_ARGUMENT;
    result = require_accepted_alt_screen(profile);
    if (result != CL_INFO_AUGMENT_OK) return result;
    if (!mutable_server_info || !api_is_complete(api) ||
        !api->is_dictionary(mutable_server_info) ||
        !profile->dictionary_key_callbacks ||
        !profile->dictionary_value_callbacks ||
        !api->dictionary_callbacks_are_verified_retaining(
            profile->dictionary_key_callbacks,
            profile->dictionary_value_callbacks))
        return CL_INFO_AUGMENT_INVALID_ARGUMENT;

    displays_key = api->string_create_utf8(displays_key_text);
    if (!displays_key) return CL_INFO_AUGMENT_ALLOCATION_FAILED;
    displays = api->dictionary_get_value(mutable_server_info, displays_key);
    if (!displays || !api->is_array(displays)) {
        api->release(displays_key);
        return CL_INFO_AUGMENT_INVALID_ARGUMENT;
    }

    result = cl_info_create_augmented_displays(
        api, displays, profile, &augmented_displays);
    if (result != CL_INFO_AUGMENT_OK) {
        api->release(displays_key);
        return result;
    }

    if (!profile->array_callbacks ||
        !api->array_callbacks_are_verified_retaining(
            profile->array_callbacks)) {
        api->release(augmented_displays);
        api->release(displays_key);
        return CL_INFO_AUGMENT_INVALID_ARGUMENT;
    }
    original_displays_hold = api->array_create_mutable(
        1, profile->array_callbacks);
    if (!original_displays_hold) {
        api->release(augmented_displays);
        api->release(displays_key);
        return CL_INFO_AUGMENT_ALLOCATION_FAILED;
    }
    if (!api->array_append_value(original_displays_hold, displays)) {
        api->release(original_displays_hold);
        api->release(augmented_displays);
        api->release(displays_key);
        return CL_INFO_AUGMENT_APPEND_FAILED;
    }

    api->dictionary_set_value((CLCFMutableDictionaryRef)mutable_server_info,
                              displays_key, augmented_displays);
    installed_displays = api->dictionary_get_value(mutable_server_info,
                                                     displays_key);
    if (!installed_displays || !api->equal(installed_displays,
                                            augmented_displays)) {
        CLCFTypeRef retained_original = api->array_get_value_at_index(
            original_displays_hold, 0);
        api->dictionary_set_value((CLCFMutableDictionaryRef)mutable_server_info,
                                  displays_key, retained_original);
        api->release(original_displays_hold);
        api->release(augmented_displays);
        api->release(displays_key);
        return CL_INFO_AUGMENT_DICTIONARY_FAILED;
    }

    api->release(original_displays_hold);
    api->release(augmented_displays);
    api->release(displays_key);
    return CL_INFO_AUGMENT_OK;
}
