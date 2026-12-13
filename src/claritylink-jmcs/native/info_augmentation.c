#include "info_augmentation.h"
#include "receiver_display_state.h"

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

static int owner_session_is_current(const CLReceiverDisplayState *state,
                                    const CLInfoSessionView *owner,
                                    uint64_t generation,
                                    CLCFTypeRef primary_displays,
                                    const CLDisplayProfile *profile) {
    return owner && state && profile && owner->generation == generation &&
           owner->displays == primary_displays && owner->profile == profile &&
           state->receiver_initialized && state->generation == generation &&
           state->primary_displays == primary_displays &&
           state->profile == profile &&
           state->supported_capabilities & CL_RECEIVER_CAP_ALT_SCREEN &&
           state->accepted_capabilities & CL_RECEIVER_CAP_ALT_SCREEN &&
           state->primary_owned_by_factory &&
           state->lifecycle != CL_RECEIVER_DISPLAY_TERMINATED &&
           (profile->augmentation_policy ==
                CL_INFO_AUGMENT_POLICY_OWNER_DESCRIPTOR_FACTORY ||
            profile->augmentation_policy ==
                CL_INFO_AUGMENT_POLICY_LAB_OWNER_DESCRIPTOR);
}

static int owner_copy_state_is_current(const CLReceiverDisplayState *state,
                                       const CLInfoSessionView *owner,
                                       uint64_t generation,
                                       CLCFTypeRef primary_displays,
                                       const CLDisplayProfile *profile) {
    return owner_session_is_current(state, owner, generation, primary_displays, profile) &&
           state->secondary_descriptor &&
           state->lifecycle == CL_RECEIVER_DISPLAY_SECONDARY_REGISTERED;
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
    if (!cl_info_uuid_is_canonical(profile->uuid))
        return CL_INFO_AUGMENT_INVALID_UUID;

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
    (void)api;
    (void)owner;
    (void)generation;
    (void)request_displays;
    (void)create_owner_descriptor;
    (void)validate_owner_descriptor;
    if (!out_displays) return CL_INFO_AUGMENT_INVALID_ARGUMENT;
    *out_displays = 0;
    return CL_INFO_AUGMENT_INVALID_ARGUMENT;
}

static CLInfoAugmentResult copy_owner_displays(
    const CLCFAPI *api, const CLInfoSessionView *owner,
    const CLReceiverDisplayOwnerContext *owner_context,
    uint64_t generation, CLCFTypeRef request_displays,
    CLInfoOwnedDescriptorFactory create_owner_descriptor,
    CLInfoOwnedDescriptorValidator validate_owner_descriptor,
    void **out_displays, CLCFTypeRef required_descriptor) {
    const CLDisplayProfile *profile;
    CLReceiverDisplayState *state;
    CLCFIndex i, count;
    CLCFTypeRef primary_descriptor;
    CLCFTypeRef descriptor;
    void *candidate = 0;
    CLInfoAugmentResult result;
    CLReceiverDisplayResult state_result;
    int newly_registered = 0;
    int lab_factory;
    if (!out_displays) return CL_INFO_AUGMENT_INVALID_ARGUMENT;
    *out_displays = 0;
    if (!owner || !owner_context || !owner_context->state || !request_displays)
        return CL_INFO_AUGMENT_INVALID_ARGUMENT;
    if (!generation || owner->generation != generation ||
        owner->displays != request_displays)
        return CL_INFO_AUGMENT_STALE_SESSION;
    profile = owner->profile;
    if (!profile) return CL_INFO_AUGMENT_INVALID_ARGUMENT;
    lab_factory = profile->augmentation_policy ==
        CL_INFO_AUGMENT_POLICY_LAB_OWNER_DESCRIPTOR;
    if (profile->augmentation_policy == CL_INFO_AUGMENT_POLICY_DISABLED)
        return CL_INFO_AUGMENT_DISABLED;
    if (!lab_factory && profile->augmentation_policy !=
        CL_INFO_AUGMENT_POLICY_OWNER_DESCRIPTOR_FACTORY)
        return CL_INFO_AUGMENT_INVALID_ARGUMENT;
    if ((lab_factory && (create_owner_descriptor || validate_owner_descriptor)) ||
        (!lab_factory && (!create_owner_descriptor || !validate_owner_descriptor)))
        return CL_INFO_AUGMENT_INVALID_ARGUMENT;
    state = owner_context->state;
    if (profile != &owner_context->profile) return CL_INFO_AUGMENT_INVALID_ARGUMENT;
    if (state->advertisement_in_progress)
        return CL_INFO_AUGMENT_STALE_SESSION;
    if (state->generation != generation || state->primary_displays != request_displays)
        return CL_INFO_AUGMENT_STALE_SESSION;
    if (!(state->supported_capabilities & CL_RECEIVER_CAP_ALT_SCREEN))
        return CL_INFO_AUGMENT_INVALID_ARGUMENT;
    if (!(state->accepted_capabilities & CL_RECEIVER_CAP_ALT_SCREEN))
        return CL_INFO_AUGMENT_CAPABILITY_NOT_ACCEPTED;
    if (!api_supports_owner_copy(api) || !profile->array_callbacks)
        return CL_INFO_AUGMENT_INVALID_ARGUMENT;
    if (!api->is_array(request_displays))
        return CL_INFO_AUGMENT_INVALID_ARGUMENT;
    if (!owner_session_is_current(state, owner, generation, request_displays, profile))
        return CL_INFO_AUGMENT_STALE_SESSION;
    if (!api->array_callbacks_are_verified_retaining(profile->array_callbacks))
        return CL_INFO_AUGMENT_INVALID_ARGUMENT;
    if (!owner_session_is_current(state, owner, generation, request_displays, profile))
        return CL_INFO_AUGMENT_STALE_SESSION;
    count = api->array_get_count(request_displays);
    if (!owner_session_is_current(state, owner, generation, request_displays, profile))
        return CL_INFO_AUGMENT_STALE_SESSION;
    if (count < 1 || count > CL_INFO_MAX_EXISTING_DISPLAYS)
        return CL_INFO_AUGMENT_INVALID_ARGUMENT;
    for (i = 0; i < count; ++i) {
        primary_descriptor = api->array_get_value_at_index(request_displays, i);
        if (!owner_session_is_current(state, owner, generation, request_displays, profile))
            return CL_INFO_AUGMENT_STALE_SESSION;
        if (!primary_descriptor || !api->is_dictionary(primary_descriptor))
            return CL_INFO_AUGMENT_INVALID_ARGUMENT;
        if (!owner_session_is_current(state, owner, generation, request_displays, profile))
            return CL_INFO_AUGMENT_STALE_SESSION;
    }
    /* A response read must never register again after a callback withdrew it. */
    if (required_descriptor && state->secondary_descriptor != required_descriptor)
        return CL_INFO_AUGMENT_STALE_SESSION;
    if (!state->secondary_descriptor) {
        state_result = cl_receiver_display_register_secondary(
            state, api, owner, generation, create_owner_descriptor,
            validate_owner_descriptor);
        if (state_result != CL_RECEIVER_DISPLAY_OK)
            return state_result == CL_RECEIVER_DISPLAY_STALE_GENERATION
                ? CL_INFO_AUGMENT_STALE_SESSION
                : state_result == CL_RECEIVER_DISPLAY_NOT_ACCEPTED
                    ? CL_INFO_AUGMENT_CAPABILITY_NOT_ACCEPTED
                    : state_result == CL_RECEIVER_DISPLAY_UNSUPPORTED
                        ? CL_INFO_AUGMENT_CAPABILITY_NOT_ACCEPTED
                        : state_result == CL_RECEIVER_DISPLAY_DUPLICATE
                            ? CL_INFO_AUGMENT_DUPLICATE_AUXILIARY
                            : CL_INFO_AUGMENT_INVALID_ARGUMENT;
        newly_registered = 1;
    }
    if (!owner_copy_state_is_current(state, owner, generation, request_displays, profile))
        return CL_INFO_AUGMENT_STALE_SESSION;
    descriptor = state->secondary_descriptor;
    if (!newly_registered) {
        if (lab_factory) {
            state_result = cl_receiver_display_register_secondary(
                state, api, owner, generation, 0, 0);
            result = state_result == CL_RECEIVER_DISPLAY_OK
                ? CL_INFO_AUGMENT_OK
                : state_result == CL_RECEIVER_DISPLAY_STALE_GENERATION
                    ? CL_INFO_AUGMENT_STALE_SESSION
                    : state_result == CL_RECEIVER_DISPLAY_NOT_ACCEPTED
                        ? CL_INFO_AUGMENT_CAPABILITY_NOT_ACCEPTED
                        : state_result == CL_RECEIVER_DISPLAY_DUPLICATE
                            ? CL_INFO_AUGMENT_DUPLICATE_AUXILIARY
                            : CL_INFO_AUGMENT_INVALID_ARGUMENT;
        } else {
            result = validate_owner_descriptor(owner, generation, request_displays,
                                               descriptor);
        }
        if (!owner_copy_state_is_current(state, owner, generation,
                                         request_displays, profile)) {
            (void)cl_receiver_display_withdraw_secondary(state, api, generation);
            return CL_INFO_AUGMENT_STALE_SESSION;
        }
        if (result != CL_INFO_AUGMENT_OK) {
            (void)cl_receiver_display_withdraw_secondary(state, api, generation);
            return result;
        }
        if (!owner_copy_state_is_current(state, owner, generation, request_displays, profile)) {
            (void)cl_receiver_display_withdraw_secondary(state, api, generation);
            return CL_INFO_AUGMENT_STALE_SESSION;
        }
    }
    candidate = api->array_create_mutable(count + 1, profile->array_callbacks);
    if (!candidate) {
        (void)cl_receiver_display_withdraw_secondary(state, api, generation);
        return CL_INFO_AUGMENT_ALLOCATION_FAILED;
    }
    if (!owner_copy_state_is_current(state, owner, generation, request_displays, profile)) {
        api->release(candidate);
        return CL_INFO_AUGMENT_STALE_SESSION;
    }
    for (i = 0; i < count; ++i) {
        primary_descriptor = api->array_get_value_at_index(request_displays, i);
        if (!owner_copy_state_is_current(state, owner, generation, request_displays, profile)) {
            api->release(candidate);
            return CL_INFO_AUGMENT_STALE_SESSION;
        }
        if (!api->array_append_value(candidate, primary_descriptor)) {
            api->release(candidate);
            (void)cl_receiver_display_withdraw_secondary(state, api, generation);
            return CL_INFO_AUGMENT_APPEND_FAILED;
        }
    }
    if (!owner_copy_state_is_current(state, owner, generation, request_displays, profile)) {
        api->release(candidate);
        return CL_INFO_AUGMENT_STALE_SESSION;
    }
    {
        int append_succeeded;
        CLCFTypeRef deferred = 0;
        state->advertisement_in_progress = 1;
        state->advertisement_generation = generation;
        append_succeeded = api->array_append_value(candidate, descriptor);
        if (state->advertisement_in_progress &&
            state->advertisement_generation == generation) {
            state->advertisement_in_progress = 0;
            state->advertisement_generation = 0;
        }
        if (state->deferred_release_descriptor == descriptor) {
            deferred = state->deferred_release_descriptor;
            state->deferred_release_descriptor = 0;
        }
        if (deferred) api->release(deferred);
        if (!append_succeeded) {
            api->release(candidate);
            (void)cl_receiver_display_withdraw_secondary(state, api, generation);
            return CL_INFO_AUGMENT_APPEND_FAILED;
        }
    }
    if (!owner_copy_state_is_current(state, owner, generation, request_displays, profile)) {
        api->release(candidate);
        return CL_INFO_AUGMENT_STALE_SESSION;
    }
    if (lab_factory) {
        state_result = cl_receiver_display_register_secondary(
            state, api, owner, generation, 0, 0);
        result = state_result == CL_RECEIVER_DISPLAY_OK
            ? CL_INFO_AUGMENT_OK
            : state_result == CL_RECEIVER_DISPLAY_STALE_GENERATION
                ? CL_INFO_AUGMENT_STALE_SESSION
                : state_result == CL_RECEIVER_DISPLAY_NOT_ACCEPTED
                    ? CL_INFO_AUGMENT_CAPABILITY_NOT_ACCEPTED
                    : state_result == CL_RECEIVER_DISPLAY_DUPLICATE
                        ? CL_INFO_AUGMENT_DUPLICATE_AUXILIARY
                        : CL_INFO_AUGMENT_INVALID_ARGUMENT;
    } else {
        result = validate_owner_descriptor(owner, generation, request_displays,
                                           descriptor);
    }
    if (result != CL_INFO_AUGMENT_OK) {
        api->release(candidate);
        (void)cl_receiver_display_withdraw_secondary(state, api, generation);
        return result;
    }
    if (!owner_copy_state_is_current(state, owner, generation, request_displays, profile)) {
        api->release(candidate);
        (void)cl_receiver_display_withdraw_secondary(state, api, generation);
        return CL_INFO_AUGMENT_STALE_SESSION;
    }
    *out_displays = candidate;
    return CL_INFO_AUGMENT_OK;
}

CLInfoAugmentResult cl_info_copy_session_displays_with_owner_context(
    const CLCFAPI *api, const CLInfoSessionView *owner,
    const CLReceiverDisplayOwnerContext *owner_context,
    uint64_t generation, CLCFTypeRef request_displays,
    CLInfoOwnedDescriptorFactory create_owner_descriptor,
    CLInfoOwnedDescriptorValidator validate_owner_descriptor,
    void **out_displays) {
    return copy_owner_displays(api, owner, owner_context, generation, request_displays,
        create_owner_descriptor, validate_owner_descriptor, out_displays, 0);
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

CLInfoAugmentResult cl_info_copy_lab_server_info(
    const CLCFAPI *api, const CLInfoSessionView *owner,
    const struct CLReceiverDisplayOwnerContext *context, uint64_t generation,
    CLCFTypeRef stock, CLCFMutableDictionaryRef (*copy_mutable)(CLCFTypeRef),
    void **out_info) {
    CLReceiverDisplayState *state;
    CLCFTypeRef key, primary, secondary;
    void *copy = 0, *array = 0;
    CLInfoAugmentResult result = CL_INFO_AUGMENT_DICTIONARY_FAILED;

    if (!out_info) return CL_INFO_AUGMENT_INVALID_ARGUMENT;
    *out_info = 0;
    if (!api_is_complete(api) || !owner || !context || !context->state ||
        owner->profile != &context->profile || !stock || !copy_mutable ||
        context->profile.augmentation_policy != CL_INFO_AUGMENT_POLICY_LAB_OWNER_DESCRIPTOR)
        return CL_INFO_AUGMENT_INVALID_ARGUMENT;
    state = context->state;
    primary = owner->displays;
    secondary = state->secondary_descriptor;
    if (!generation || !primary || !secondary ||
        !owner_copy_state_is_current(state, owner, generation, primary, &context->profile))
        return CL_INFO_AUGMENT_STALE_SESSION;
    if (!api->is_dictionary(stock)) return CL_INFO_AUGMENT_INVALID_ARGUMENT;
    key = api->string_create_utf8("displays");
    if (!key) return CL_INFO_AUGMENT_ALLOCATION_FAILED;
    if (api->dictionary_get_value(stock, key) != primary) goto done;
    copy = copy_mutable(stock);
    if (!copy || copy == stock || !api->is_dictionary(copy) ||
        api->dictionary_get_value(copy, key) != primary || !api->equal(copy, stock))
        goto done;
    if (state->secondary_descriptor != secondary) {
        result = CL_INFO_AUGMENT_STALE_SESSION;
        goto done;
    }
    result = copy_owner_displays(api, owner, context, generation, primary,
                                 0, 0, &array, secondary);
    if (result != CL_INFO_AUGMENT_OK) goto done;
    api->dictionary_set_value(copy, key, array);
    if (api->dictionary_get_value(copy, key) != array)
        result = CL_INFO_AUGMENT_DICTIONARY_FAILED;

done:
    release_if(api, array);
    api->release(key);
    if (result == CL_INFO_AUGMENT_OK &&
        (state->secondary_descriptor != secondary ||
         !owner_copy_state_is_current(state, owner, generation, primary, &context->profile)))
        result = CL_INFO_AUGMENT_STALE_SESSION;
    if (result == CL_INFO_AUGMENT_OK) *out_info = copy;
    else release_if(api, copy);
    return result;
}

CLInfoAugmentResult cl_info_encode_lab_response(
    const CLCFAPI *api, const CLInfoSessionView *owner,
    const CLReceiverDisplayOwnerContext *context, uint64_t generation,
    const CLInfoLabResponse *input, CLCFTypeRef *out_data) {
    CLReceiverDisplayState *state;
    CLCFTypeRef displays, data = 0;
    void *copy = 0;
    CLInfoAugmentResult result = CL_INFO_AUGMENT_INVALID_ARGUMENT;

    if (!out_data) return CL_INFO_AUGMENT_INVALID_ARGUMENT;
    *out_data = 0;
    if (!api_is_complete(api) || !owner || !context || !context->state ||
        owner->profile != &context->profile || !owner->displays || !input ||
        !input->stock || !input->primary_descriptor || !input->copy_mutable ||
        !input->encode || context->profile.augmentation_policy !=
            CL_INFO_AUGMENT_POLICY_LAB_OWNER_DESCRIPTOR)
        return CL_INFO_AUGMENT_INVALID_ARGUMENT;
    if (!generation || generation != owner->generation)
        return CL_INFO_AUGMENT_STALE_SESSION;
    if (require_accepted_alt_screen(owner->profile) != CL_INFO_AUGMENT_OK ||
        !(input->accepted & CL_RECEIVER_CAP_ALT_SCREEN))
        return CL_INFO_AUGMENT_CAPABILITY_NOT_ACCEPTED;

    /* Borrow identities only for this call. Never rebind or end an existing
     * registration, even if this request has an equal primary dictionary. */
    state = context->state;
    displays = owner->displays;
    if (state->lifecycle != CL_RECEIVER_DISPLAY_UNINITIALIZED ||
        cl_receiver_display_state_init(state) != CL_RECEIVER_DISPLAY_OK ||
        cl_receiver_display_begin_session(state, api, generation, displays,
            input->primary_descriptor, owner->profile) != CL_RECEIVER_DISPLAY_OK)
        return CL_INFO_AUGMENT_INVALID_ARGUMENT;
    if (cl_receiver_display_set_capabilities(state, generation,
            input->supported, input->accepted) != CL_RECEIVER_DISPLAY_OK ||
        cl_receiver_display_set_geometry(state, generation,
            &input->geometry) != CL_RECEIVER_DISPLAY_OK ||
        cl_receiver_display_set_lab_max_fps(state, generation,
            input->fps) != CL_RECEIVER_DISPLAY_OK ||
        cl_receiver_display_register_secondary(state, api, owner, generation,
            0, 0) != CL_RECEIVER_DISPLAY_OK)
        goto done;

    result = cl_info_copy_lab_server_info(api, owner, context, generation,
        input->stock, input->copy_mutable, &copy);
    if (result == CL_INFO_AUGMENT_OK) {
        data = input->encode(copy);
        api->release(copy);
        if (!data) result = CL_INFO_AUGMENT_DICTIONARY_FAILED;
        if (!owner_copy_state_is_current(state, owner, generation, displays,
                                         &context->profile))
            result = CL_INFO_AUGMENT_STALE_SESSION;
    }

done:
    /* Release can itself notify the owner of shutdown. Recheck the view
     * after the last callback and discard any now-stale serialized bytes. */
    if (cl_receiver_display_end_session(state, api, generation) != CL_RECEIVER_DISPLAY_OK ||
        owner->generation != generation || owner->displays != displays ||
        owner->profile != &context->profile || state->generation != generation ||
        state->lifecycle != CL_RECEIVER_DISPLAY_TERMINATED)
        result = CL_INFO_AUGMENT_STALE_SESSION;
    if (result == CL_INFO_AUGMENT_OK) *out_data = data;
    else release_if(api, data);
    return result;
}
