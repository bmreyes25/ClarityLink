#include <CoreFoundation/CoreFoundation.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <limits.h>

#include "../../../src/claritylink-jmcs/native/info_augmentation.h"
#include "../../../src/claritylink-jmcs/native/receiver_display_state.h"

static int fail_string_at;
static int string_calls;
static int fail_number_create;
static int fail_dictionary_create;
static int fail_dictionary_set_at;
static int dictionary_set_calls;
static int fail_array_create;
static int array_append_calls;
static int fail_array_append_at;
static int callbacks_retain = 1;
static int fail_negative_count;
static int equal_calls;
static int fail_equal_at;
static int array_create_calls;
static int fail_array_create_at;
static int api_created;
static int api_released;
static int insertion_retains_children = 1;
static int dictionary_retention_observed;
static int array_retention_observed;

static CLCFMutableDictionaryRef create_dictionary(
    CLCFIndex capacity, const void *key_callbacks,
    const void *value_callbacks) {
    CLCFMutableDictionaryRef result;
    if (fail_dictionary_create) return NULL;
    result = CFDictionaryCreateMutable(
        kCFAllocatorDefault, capacity,
        (const CFDictionaryKeyCallBacks *)key_callbacks,
        (const CFDictionaryValueCallBacks *)value_callbacks);
    if (result) ++api_created;
    return result;
}

static void set_value(CLCFMutableDictionaryRef dictionary,
                      CLCFTypeRef key, CLCFTypeRef value) {
    ++dictionary_set_calls;
    if (dictionary_set_calls == fail_dictionary_set_at) return;
    {
        CFIndex before = CFGetTypeID(value) == CFDataGetTypeID()
                             ? CFGetRetainCount(value) : LONG_MAX;
        CFDictionarySetValue((CFMutableDictionaryRef)dictionary, key, value);
        if (before != LONG_MAX) {
            if (CFGetRetainCount(value) <= before) insertion_retains_children = 0;
            else dictionary_retention_observed = 1;
        }
    }
}

static CLCFTypeRef get_value(CLCFTypeRef dictionary, CLCFTypeRef key) {
    return CFDictionaryGetValue((CFDictionaryRef)dictionary, key);
}

static int is_array(CLCFTypeRef value) {
    return CFGetTypeID(value) == CFArrayGetTypeID();
}

static int is_dictionary(CLCFTypeRef value) {
    return CFGetTypeID(value) == CFDictionaryGetTypeID();
}

static int uuid_equal(CLCFTypeRef value, const char *canonical_uuid) {
    char existing[37];
    size_t i;
    if (CFGetTypeID(value) != CFStringGetTypeID() ||
        !CFStringGetCString((CFStringRef)value, existing, sizeof(existing),
                            kCFStringEncodingUTF8))
        return 0;
    for (i = 0; i < sizeof(existing); ++i) {
        char a = existing[i], b = canonical_uuid[i];
        if (a >= 'A' && a <= 'F') a = (char)(a - 'A' + 'a');
        if (b >= 'A' && b <= 'F') b = (char)(b - 'A' + 'a');
        if (a != b) return 0;
        if (!a) return 1;
    }
    return 0;
}

static CLCFIndex array_count(CLCFTypeRef array) {
    if (fail_negative_count) return -1;
    return (CLCFIndex)CFArrayGetCount((CFArrayRef)array);
}

static CLCFTypeRef array_value(CLCFTypeRef array, CLCFIndex index) {
    return CFArrayGetValueAtIndex((CFArrayRef)array, (CFIndex)index);
}

static void *create_array(CLCFIndex capacity, const void *callbacks) {
    CFMutableArrayRef result;
    ++array_create_calls;
    if (fail_array_create || array_create_calls == fail_array_create_at)
        return NULL;
    result = CFArrayCreateMutable(kCFAllocatorDefault, capacity,
                                  (const CFArrayCallBacks *)callbacks);
    if (result) ++api_created;
    return result;
}

static int append_value(void *array, CLCFTypeRef value) {
    ++array_append_calls;
    if (array_append_calls == fail_array_append_at) return 0;
    {
        CFIndex before = CFGetTypeID(value) == CFDataGetTypeID()
                             ? CFGetRetainCount(value) : LONG_MAX;
        CFArrayAppendValue((CFMutableArrayRef)array, value);
        if (before != LONG_MAX) {
            if (CFGetRetainCount(value) <= before) insertion_retains_children = 0;
            else array_retention_observed = 1;
        }
    }
    return 1;
}

static CLCFTypeRef create_string(const char *value) {
    CLCFTypeRef result;
    ++string_calls;
    if (fail_string_at == string_calls) return NULL;
    result = CFStringCreateWithCString(kCFAllocatorDefault, value,
                                       kCFStringEncodingUTF8);
    if (result) ++api_created;
    return result;
}

static CLCFTypeRef create_number(int64_t value) {
    CLCFTypeRef result;
    if (fail_number_create) return NULL;
    result = CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt64Type, &value);
    if (result) ++api_created;
    return result;
}

static int is_type111(CLCFTypeRef value) {
    if (CFGetTypeID(value) == CFNumberGetTypeID()) {
        int64_t number = 0;
        return CFNumberGetValue((CFNumberRef)value, kCFNumberSInt64Type,
                                &number) && number == 111;
    }
    return CFGetTypeID(value) == CFStringGetTypeID() &&
           CFStringCompare((CFStringRef)value, CFSTR("111"), 0) == kCFCompareEqualTo;
}

static int values_equal(CLCFTypeRef left, CLCFTypeRef right) {
    ++equal_calls;
    if (fail_equal_at == equal_calls) return 0;
    return CFEqual(left, right) ? 1 : 0;
}

static int dictionary_callbacks_retain(const void *keys, const void *values) {
    return callbacks_retain && keys == &kCFTypeDictionaryKeyCallBacks &&
           values == &kCFTypeDictionaryValueCallBacks;
}

static int array_callbacks_retain(const void *callbacks) {
    return callbacks_retain && callbacks == &kCFTypeArrayCallBacks;
}

static void release_value(CLCFTypeRef value) {
    ++api_released;
    CFRelease(value);
}

static const CLCFAPI api = {
    create_dictionary, set_value, get_value, is_array, is_dictionary, uuid_equal,
    array_count, array_value, create_array, append_value,
    create_string, create_number, values_equal, is_type111,
    dictionary_callbacks_retain,
    array_callbacks_retain, release_value
};

static CFDataRef serialize(CFTypeRef value) {
    CFErrorRef error = NULL;
    CFDataRef data = CFPropertyListCreateData(
        kCFAllocatorDefault, value, kCFPropertyListBinaryFormat_v1_0, 0, &error);
    if (error) CFRelease(error);
    return data;
}

static void assert_primary_unchanged(CFDictionaryRef primary,
                                     CFNumberRef expected_uuid) {
    CFStringRef uuid_key = CFSTR("uuid");
    const void *uuid = CFDictionaryGetValue(primary, uuid_key);
    int64_t number = 0;
    assert(uuid && CFGetTypeID(uuid) == CFNumberGetTypeID());
    assert(CFEqual(uuid, expected_uuid));
    assert(CFNumberGetValue((CFNumberRef)uuid, kCFNumberSInt64Type, &number));
    assert(number == 0x5eed);
}

static void assert_api_balanced(int created_before, int released_before) {
    assert(api_created - created_before == api_released - released_before);
}

/* Model an owner ending the session synchronously during CF construction. */
static CLInfoSessionView *ending_session;
static int owner_descriptor_valid = 1;
static int owner_validation_calls;
static int owner_factory_calls;
static CLInfoSessionView *validating_session;
static int withdraw_on_final_validation;
static CLCFTypeRef owner_factory_result;
static int withdraw_during_factory;
static CLReceiverDisplayState *owner_test_state;
static int withdraw_on_secondary_append;
static uint64_t owner_test_generation;

static void withdraw_during_validation(CLCFTypeRef borrowed) {
    assert(borrowed && borrowed == owner_test_state->secondary_descriptor);
    assert(cl_receiver_display_withdraw_secondary(
        owner_test_state, &api, owner_test_generation) == CL_RECEIVER_DISPLAY_OK);
    assert(!owner_test_state->secondary_descriptor);
    assert(owner_test_state->deferred_release_descriptor == borrowed);
}

static CLCFIndex count_and_end_session(CLCFTypeRef array) {
    CLCFIndex count = array_count(array);
    assert(cl_receiver_display_end_session(owner_test_state, &api,
        owner_test_generation) == CL_RECEIVER_DISPLAY_OK);
    return count;
}

static CLCFIndex count_new_array_and_end(CLCFTypeRef array) {
    return array == owner_test_state->primary_displays
        ? array_count(array) : count_and_end_session(array);
}

static int compare_and_withdraw(CLCFTypeRef left, CLCFTypeRef right) {
    if (owner_test_state->secondary_descriptor)
        withdraw_during_validation(owner_test_state->secondary_descriptor);
    return values_equal(left, right);
}

static CLInfoAugmentResult validate_and_withdraw(
    const CLInfoSessionView *owner, uint64_t generation,
    CLCFTypeRef primary, CLCFTypeRef secondary) {
    assert(owner->generation == generation && owner->displays == primary);
    withdraw_during_validation(secondary);
    return CL_INFO_AUGMENT_OK;
}

static int append_and_withdraw_secondary(void *array, CLCFTypeRef value) {
    if (withdraw_on_secondary_append && value == owner_factory_result) {
        withdraw_on_secondary_append = 0;
        assert(cl_receiver_display_withdraw_secondary(
            owner_test_state, &api, owner_test_generation) == CL_RECEIVER_DISPLAY_OK);
    }
    return append_value(array, value);
}

static CLInfoAugmentResult validate_owner_secondary(
    const CLInfoSessionView *owner, uint64_t generation,
    CLCFTypeRef primary_displays, CLCFTypeRef secondary_descriptor) {
    CFStringRef type_key = CFSTR("type");
    CFStringRef uuid_key = CFSTR("uuid");
    CFStringRef width_key = CFSTR("widthPixels");
    CFStringRef height_key = CFSTR("heightPixels");
    CLCFTypeRef type;
    CLCFTypeRef uuid;
    CLCFTypeRef width;
    CLCFTypeRef height;
    int64_t type_value = 0, width_value = 0, height_value = 0;
    ++owner_validation_calls;
    if (owner->generation != generation || owner->displays != primary_displays)
        return CL_INFO_AUGMENT_STALE_SESSION;
    if (!owner_test_state ||
        !(owner_test_state->accepted_capabilities & CL_RECEIVER_CAP_ALT_SCREEN))
        return CL_INFO_AUGMENT_CAPABILITY_NOT_ACCEPTED;
    if (!secondary_descriptor) return CL_INFO_AUGMENT_OK;
    type = CFDictionaryGetValue(secondary_descriptor, type_key);
    uuid = CFDictionaryGetValue(secondary_descriptor, uuid_key);
    width = CFDictionaryGetValue(secondary_descriptor, width_key);
    height = CFDictionaryGetValue(secondary_descriptor, height_key);
    if (!owner_descriptor_valid || !type ||
        !CFNumberGetValue(type, kCFNumberSInt64Type, &type_value) ||
        type_value != 111 || !uuid || CFGetTypeID(uuid) != CFStringGetTypeID() ||
        !uuid || !width || !height ||
        !CFNumberGetValue(width, kCFNumberSInt64Type, &width_value) ||
        !CFNumberGetValue(height, kCFNumberSInt64Type, &height_value) ||
        width_value <= 0 || height_value <= 0 ||
        CFEqual(uuid, CFDictionaryGetValue(
            CFArrayGetValueAtIndex(primary_displays, 0), uuid_key)))
        return CL_INFO_AUGMENT_INVALID_ARGUMENT;
    if (withdraw_on_final_validation && owner_validation_calls == 3) {
        validating_session->generation = 0;
        return CL_INFO_AUGMENT_OK;
    }
    return CL_INFO_AUGMENT_OK;
}

static CLInfoAugmentResult create_owner_secondary(
    const CLInfoSessionView *owner, uint64_t generation,
    CLCFTypeRef primary_displays, CLCFTypeRef *out_owned_descriptor) {
    (void)primary_displays;
    ++owner_factory_calls;
    *out_owned_descriptor = NULL;
    if (!owner_factory_result) return CL_INFO_AUGMENT_ALLOCATION_FAILED;
    *out_owned_descriptor = CFRetain(owner_factory_result);
    ++api_created; /* Track the factory's owned retain in the ledger. */
    if (withdraw_during_factory)
        ((CLInfoSessionView *)owner)->generation = generation + 1;
    return CL_INFO_AUGMENT_OK;
}

static const CLInfoSessionView *copying_owner;

static int withdraw_while_copying_primary(void *array, CLCFTypeRef value) {
    assert(value == owner_test_state->primary_descriptor);
    assert(cl_receiver_display_withdraw_secondary(
        owner_test_state, &api, owner_test_generation) == CL_RECEIVER_DISPLAY_OK);
    assert(owner_test_state->deferred_release_descriptor == owner_factory_result);
    assert(cl_receiver_display_register_secondary(
        owner_test_state, &api, copying_owner, owner_test_generation,
        create_owner_secondary, validate_owner_secondary) ==
        CL_RECEIVER_DISPLAY_INVALID_STATE);
    return append_value(array, value);
}

static int append_and_end(void *array, CLCFTypeRef value) {
    ending_session->generation = 0;
    return append_value(array, value);
}

static void test_session_handoff(CFArrayRef current, CFArrayRef foreign,
                                 const CLDisplayProfile *accepted) {
    const uint64_t generation = ((uint64_t)1 << 32) + 7;
    CLDisplayProfile config = *accepted;
    CLInfoSessionView owner = {0};
    CLCFAPI ending_api = api;
    void *out = &owner;
    int created = api_created, released = api_released;
    assert(current != foreign && CFEqual(current, foreign));
    assert(cl_info_copy_session_displays(&api, &owner, 0, current, &out)
           == CL_INFO_AUGMENT_STALE_SESSION && !out);
    owner.generation = generation;
    owner.displays = current;
    owner.profile = &config;
    assert(cl_info_copy_session_displays(&api, &owner, 7, current, &out)
           == CL_INFO_AUGMENT_STALE_SESSION && !out);
    assert(cl_info_copy_session_displays(&api, &owner, generation, foreign, &out)
           == CL_INFO_AUGMENT_STALE_SESSION && !out);
    config.capability_state = CL_INFO_CAPABILITY_UNNEGOTIATED;
    assert(cl_info_copy_session_displays(&api, &owner, generation, current, &out)
           == CL_INFO_AUGMENT_CAPABILITY_NOT_ACCEPTED && !out);
    assert(api_created == created);
    config = *accepted;
    ending_api.array_append_value = append_and_end;
    ending_session = &owner;
    assert(cl_info_copy_session_displays(&ending_api, &owner, generation, current, &out)
           == CL_INFO_AUGMENT_STALE_SESSION && !out);
    ending_session = NULL;
    assert_api_balanced(created, released);
    assert(CFArrayGetCount(current) == 1);
    owner.generation = generation + 1;
    assert(cl_info_copy_session_displays(&api, &owner, generation, current, &out)
           == CL_INFO_AUGMENT_STALE_SESSION && !out);
    assert(cl_info_copy_session_displays(&api, &owner, generation + 1, current, &out)
           == CL_INFO_AUGMENT_OK && out);
    assert(CFArrayGetCount(out) == 2);
    assert(CFArrayGetValueAtIndex(out, 0) == CFArrayGetValueAtIndex(current, 0));
    api.release(out);
    assert_api_balanced(created, released);
}

static void test_owner_descriptor(CFArrayRef primary,
                                  CFDictionaryRef secondary,
                                  const CLDisplayProfile *accepted) {
    uint64_t generation = ((uint64_t)1 << 32) + 17;
    CLReceiverDisplayState state = {0};
    CLReceiverDisplayOwnerContext context = {0};
    CLDisplayProfile standalone_profile = {0};
    CLInfoSessionView standalone_owner;
    CLCFAPI withdrawing_api = api;
    CLInfoSessionView owner = {generation, primary, &context.profile};
    void *out = NULL;
    context.profile = *accepted;
    context.profile.augmentation_policy = CL_INFO_AUGMENT_POLICY_OWNER_DESCRIPTOR_FACTORY;
    context.state = &state;
    owner_test_state = &state;
    owner_test_generation = generation;
    assert(cl_receiver_display_state_init(&state) == CL_RECEIVER_DISPLAY_OK);
    assert(cl_receiver_display_begin_session(&state, &api, generation, primary,
        CFArrayGetValueAtIndex(primary, 0), &context.profile) == CL_RECEIVER_DISPLAY_OK);
    standalone_profile.augmentation_policy =
        CL_INFO_AUGMENT_POLICY_OWNER_DESCRIPTOR_FACTORY;
    standalone_owner = owner;
    standalone_owner.profile = &standalone_profile;
    out = &state;
    assert(cl_info_copy_session_displays_with_owner_context(
        &api, &standalone_owner, &context, generation, primary,
        create_owner_secondary, validate_owner_secondary, &out) ==
        CL_INFO_AUGMENT_INVALID_ARGUMENT && !out);
    assert(state.lifecycle == CL_RECEIVER_DISPLAY_PRIMARY_ONLY &&
           state.primary_descriptor == CFArrayGetValueAtIndex(primary, 0));
    assert(cl_receiver_display_set_capabilities(&state, generation, 0,
        CL_RECEIVER_CAP_ALT_SCREEN) == CL_RECEIVER_DISPLAY_UNSUPPORTED);
    assert(cl_receiver_display_set_geometry(&state, generation,
        &(CLReceiverDisplayGeometry){100, 60, 800, 480, 0, 0, 800, 480}) ==
        CL_RECEIVER_DISPLAY_OK);
    assert(cl_receiver_display_set_capabilities(&state, generation,
        CL_RECEIVER_CAP_ALT_SCREEN, 0) == CL_RECEIVER_DISPLAY_OK);
    owner_factory_calls = 0;
    assert(cl_info_copy_session_displays_with_owner_context(
        &api, &owner, &context, generation, primary, create_owner_secondary,
        validate_owner_secondary, &out) == CL_INFO_AUGMENT_CAPABILITY_NOT_ACCEPTED && !out);
    assert(owner_factory_calls == 0);
    assert(cl_receiver_display_set_capabilities(&state, generation,
        CL_RECEIVER_CAP_ALT_SCREEN, CL_RECEIVER_CAP_ALT_SCREEN) == CL_RECEIVER_DISPLAY_OK);

    owner_validation_calls = 0;
    owner_factory_calls = 0;
    owner_factory_result = secondary;
    owner_descriptor_valid = 0;
    assert(cl_receiver_display_register_secondary(&state, &api, &owner, generation,
        create_owner_secondary, validate_owner_secondary) ==
        CL_RECEIVER_DISPLAY_INVALID_ARGUMENT);
    assert(!state.secondary_descriptor &&
           state.lifecycle == CL_RECEIVER_DISPLAY_CAPABILITIES_READY);
    owner_validation_calls = 0;
    owner_factory_calls = 0;
    assert(cl_info_copy_session_displays_with_owner_context(
        &api, &owner, &context, generation, primary, create_owner_secondary,
        validate_owner_secondary,
        &out) == CL_INFO_AUGMENT_INVALID_ARGUMENT && !out);
    assert(owner_factory_calls == 1);
    owner_descriptor_valid = 1;
    owner_validation_calls = 0;
    owner_factory_calls = 0;
    assert(cl_info_copy_session_displays_with_owner_context(
        &api, &owner, &context, generation, primary, create_owner_secondary,
        validate_owner_secondary,
        &out) == CL_INFO_AUGMENT_OK && out);
    assert(CFArrayGetCount(out) == CFArrayGetCount(primary) + 1);
    assert(CFArrayGetValueAtIndex(out, 0) == CFArrayGetValueAtIndex(primary, 0));
    assert(CFArrayGetValueAtIndex(out, CFArrayGetCount(out) - 1) == secondary);
    assert(CFDictionaryGetCount(CFArrayGetValueAtIndex(out,
        CFArrayGetCount(out) - 1)) == CFDictionaryGetCount(secondary));
    assert(owner_validation_calls == 3 && owner_factory_calls == 1);
    assert(state.lifecycle == CL_RECEIVER_DISPLAY_SECONDARY_REGISTERED &&
           state.primary_descriptor == CFArrayGetValueAtIndex(primary, 0) &&
           state.secondary_descriptor == secondary);
    api.release(out);
    assert(cl_receiver_display_register_secondary(&state, &api, &owner, generation,
        create_owner_secondary, validate_owner_secondary) ==
        CL_RECEIVER_DISPLAY_DUPLICATE);
    assert(cl_info_copy_session_displays_with_owner_context(
        &api, &owner, &context, generation, primary, create_owner_secondary,
        validate_and_withdraw, &out) == CL_INFO_AUGMENT_STALE_SESSION && !out);
    assert(!state.deferred_release_descriptor && !state.advertisement_in_progress);
    assert(cl_receiver_display_register_secondary(&state, &api, &owner, generation,
        create_owner_secondary, validate_owner_secondary) == CL_RECEIVER_DISPLAY_OK);
    assert(cl_receiver_display_set_capabilities(&state, generation,
        CL_RECEIVER_CAP_ALT_SCREEN, 0) == CL_RECEIVER_DISPLAY_OK);
    assert(cl_info_copy_session_displays_with_owner_descriptor(
        &api, &owner, generation, primary, create_owner_secondary,
        validate_owner_secondary, &out) == CL_INFO_AUGMENT_INVALID_ARGUMENT && !out);
    assert(state.lifecycle == CL_RECEIVER_DISPLAY_SECONDARY_REGISTERED &&
           !state.accepted_capabilities && state.secondary_descriptor);
    assert(cl_info_copy_session_displays_with_owner_context(
        &api, &owner, &context, generation, primary, create_owner_secondary,
        validate_owner_secondary, &out) ==
        CL_INFO_AUGMENT_CAPABILITY_NOT_ACCEPTED && !out);
    assert(cl_receiver_display_set_capabilities(&state, generation,
        CL_RECEIVER_CAP_ALT_SCREEN, CL_RECEIVER_CAP_ALT_SCREEN) ==
        CL_RECEIVER_DISPLAY_NOT_ACCEPTED);
    assert(cl_receiver_display_set_capabilities(&state, generation, 0, 0) ==
        CL_RECEIVER_DISPLAY_OK);
    assert(!state.supported_capabilities && !state.accepted_capabilities &&
           state.secondary_descriptor);
    assert(cl_receiver_display_withdraw_secondary(&state, &api, generation) ==
        CL_RECEIVER_DISPLAY_OK);
    context.profile.augmentation_policy = CL_INFO_AUGMENT_POLICY_DISABLED;
    owner_factory_calls = 0;
    assert(cl_info_copy_session_displays_with_owner_context(
        &api, &owner, &context, generation, primary, create_owner_secondary,
        validate_owner_secondary, &out) == CL_INFO_AUGMENT_DISABLED && !out);
    assert(owner_factory_calls == 0);
    context.profile.augmentation_policy = CL_INFO_AUGMENT_POLICY_OWNER_DESCRIPTOR_FACTORY;
    owner.generation = generation + 2;
    owner_factory_calls = 0;
    assert(cl_info_copy_session_displays_with_owner_context(
        &api, &owner, &context, generation, primary, create_owner_secondary,
        validate_owner_secondary, &out) == CL_INFO_AUGMENT_STALE_SESSION && !out);
    assert(owner_factory_calls == 0);
    owner.generation = generation;
    assert(cl_receiver_display_end_session(&state, &api, generation) ==
        CL_RECEIVER_DISPLAY_OK);
    generation += 1;
    assert(cl_receiver_display_state_init(&state) == CL_RECEIVER_DISPLAY_OK);
    assert(cl_receiver_display_begin_session(&state, &api, generation, primary,
        CFArrayGetValueAtIndex(primary, 0), &context.profile) == CL_RECEIVER_DISPLAY_OK);
    assert(cl_receiver_display_set_geometry(&state, generation,
        &(CLReceiverDisplayGeometry){100, 60, 800, 480, 0, 0, 800, 480}) ==
        CL_RECEIVER_DISPLAY_OK);
    assert(cl_receiver_display_set_capabilities(&state, generation,
        CL_RECEIVER_CAP_ALT_SCREEN, CL_RECEIVER_CAP_ALT_SCREEN) == CL_RECEIVER_DISPLAY_OK);
    owner.generation = generation;
    owner_validation_calls = 0;
    owner_factory_calls = 0;
    withdraw_during_factory = 1;
    assert(cl_info_copy_session_displays_with_owner_context(
        &api, &owner, &context, generation, primary, create_owner_secondary,
        validate_owner_secondary,
        &out) == CL_INFO_AUGMENT_STALE_SESSION && !out);
    assert(owner_factory_calls == 1);
    validating_session = &owner;
    withdraw_during_factory = 0;
    assert(cl_receiver_display_end_session(&state, &api, generation) ==
        CL_RECEIVER_DISPLAY_OK);
    generation += 1;
    assert(cl_receiver_display_begin_session(&state, &api, generation, primary,
        CFArrayGetValueAtIndex(primary, 0), &context.profile) == CL_RECEIVER_DISPLAY_OK);
    assert(cl_receiver_display_set_geometry(&state, generation,
        &(CLReceiverDisplayGeometry){100, 60, 800, 480, 0, 0, 800, 480}) ==
        CL_RECEIVER_DISPLAY_OK);
    assert(cl_receiver_display_set_capabilities(&state, generation,
        CL_RECEIVER_CAP_ALT_SCREEN, CL_RECEIVER_CAP_ALT_SCREEN) == CL_RECEIVER_DISPLAY_OK);
    owner.generation = generation;
    withdraw_on_final_validation = 1;
    assert(cl_info_copy_session_displays_with_owner_context(
        &api, &owner, &context, generation, primary, create_owner_secondary,
        validate_owner_secondary,
        &out) == CL_INFO_AUGMENT_STALE_SESSION && !out);
    validating_session = NULL;
    withdraw_on_final_validation = 0;
    assert(!state.secondary_descriptor &&
           state.lifecycle == CL_RECEIVER_DISPLAY_CAPABILITIES_READY);
    assert(cl_receiver_display_end_session(&state, &api, generation) ==
        CL_RECEIVER_DISPLAY_OK);
    generation += 1;
    assert(cl_receiver_display_begin_session(&state, &api, generation, primary,
        CFArrayGetValueAtIndex(primary, 0), &context.profile) == CL_RECEIVER_DISPLAY_OK);
    assert(cl_receiver_display_set_geometry(&state, generation,
        &(CLReceiverDisplayGeometry){100, 60, 800, 480, 0, 0, 800, 480}) ==
        CL_RECEIVER_DISPLAY_OK);
    assert(cl_receiver_display_set_capabilities(&state, generation,
        CL_RECEIVER_CAP_ALT_SCREEN, CL_RECEIVER_CAP_ALT_SCREEN) == CL_RECEIVER_DISPLAY_OK);
    owner.generation = generation;
    owner_validation_calls = 0;
    owner_factory_calls = 0;
    owner_test_generation = generation;
    int before_create = api_created, before_release = api_released;
    copying_owner = &owner;
    withdrawing_api.array_append_value = withdraw_while_copying_primary;
    assert(cl_info_copy_session_displays_with_owner_context(
        &withdrawing_api, &owner, &context, generation, primary,
        create_owner_secondary, validate_owner_secondary, &out) ==
        CL_INFO_AUGMENT_STALE_SESSION && !out);
    assert(!state.secondary_descriptor && !state.deferred_release_descriptor &&
           !state.advertisement_in_progress && state.primary_displays == primary);
    assert_api_balanced(before_create, before_release);
    copying_owner = NULL;

    /* A fresh copy may register again once the interrupted copy has unwound. */
    assert(cl_info_copy_session_displays_with_owner_context(
        &api, &owner, &context, generation, primary,
        create_owner_secondary, validate_owner_secondary, &out) ==
        CL_INFO_AUGMENT_OK && out);
    assert(CFArrayGetCount(out) == 2 &&
           CFArrayGetValueAtIndex(out, 0) == state.primary_descriptor &&
           CFArrayGetValueAtIndex(out, 1) == owner_factory_result);
    api.release(out);
    out = NULL;

    withdrawing_api.array_append_value = append_and_withdraw_secondary;
    withdraw_on_secondary_append = 1;
    assert(cl_info_copy_session_displays_with_owner_context(
        &withdrawing_api, &owner, &context, generation, primary,
        create_owner_secondary, validate_owner_secondary, &out) ==
        CL_INFO_AUGMENT_STALE_SESSION && !out);
    assert(!state.secondary_descriptor &&
           state.lifecycle == CL_RECEIVER_DISPLAY_CAPABILITIES_READY &&
           !state.deferred_release_descriptor && !state.advertisement_in_progress);
    assert(cl_receiver_display_end_session(&state, &api, generation) ==
        CL_RECEIVER_DISPLAY_OK);
}

static void *copy_info(CLCFTypeRef stock) {
    CFMutableDictionaryRef copy = CFDictionaryCreateMutableCopy(NULL, 0, stock);
    if (copy) ++api_created;
    return copy;
}

static CLCFTypeRef encode_info(CLCFTypeRef response) {
    CFDataRef data = serialize(response);
    if (data) ++api_created;
    return data;
}

static CLInfoSessionView *closing_view;

static CLCFTypeRef encode_and_close(CLCFTypeRef response) {
    CLCFTypeRef data = encode_info(response);
    closing_view->generation = 0;
    return data;
}

static CLCFTypeRef reject_encoding(CLCFTypeRef response) {
    assert(response);
    return NULL;
}

static void test_scoped_publication(CFDictionaryRef stock, CFArrayRef other,
                                    const CLDisplayProfile *accepted) {
    const uint64_t generation = ((uint64_t)1 << 32) + 73;
    CFArrayRef displays = CFDictionaryGetValue(stock, CFSTR("displays"));
    CLInfoLabResponse input = {stock, CFArrayGetValueAtIndex(displays, 0),
        {100, 60, 800, 480, 80, 40, 640, 400}, 24, CL_RECEIVER_CAP_ALT_SCREEN,
        CL_RECEIVER_CAP_ALT_SCREEN, copy_info, encode_info};
    assert(displays != other && CFEqual(displays, other));
    for (int mode = 0; mode < 8; ++mode) {
        CLReceiverDisplayState state = {0};
        CLReceiverDisplayOwnerContext context = {*accepted, &state};
        CLInfoSessionView view = {generation, displays, &context.profile};
        CLInfoLabResponse request = input;
        CLCFTypeRef data = NULL;
        int created = api_created, released = api_released;
        CLInfoAugmentResult expected = CL_INFO_AUGMENT_OK;
        context.profile.augmentation_policy = CL_INFO_AUGMENT_POLICY_LAB_OWNER_DESCRIPTOR;
        if (mode == 1) {
            view.displays = other;
            expected = CL_INFO_AUGMENT_DICTIONARY_FAILED;
        } else if (mode == 2) {
            request.encode = reject_encoding;
            expected = CL_INFO_AUGMENT_DICTIONARY_FAILED;
        } else if (mode == 3) {
            request.encode = encode_and_close;
            closing_view = &view;
            expected = CL_INFO_AUGMENT_STALE_SESSION;
        } else if (mode == 4) {
            context.profile.capability_state = CL_INFO_CAPABILITY_UNNEGOTIATED;
            expected = CL_INFO_AUGMENT_CAPABILITY_NOT_ACCEPTED;
        } else if (mode == 5 || mode == 7) {
            CFMutableDictionaryRef dup_primary = CFDictionaryCreateMutable(
                kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks,
                &kCFTypeDictionaryValueCallBacks);
            CFMutableArrayRef dup_displays = CFArrayCreateMutable(
                kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
            CFMutableDictionaryRef dup_stock = CFDictionaryCreateMutable(
                kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks,
                &kCFTypeDictionaryValueCallBacks);
            assert(dup_primary && dup_displays && dup_stock);
            if (mode == 5) {
                CFDictionarySetValue(dup_primary, CFSTR("uuid"),
                                     CFSTR("00000000-0000-4000-8000-000000000001"));
                expected = CL_INFO_AUGMENT_DUPLICATE_AUXILIARY;
            } else {
                expected = CL_INFO_AUGMENT_INVALID_ARGUMENT;
            }
            CFArrayAppendValue(dup_displays, dup_primary);
            CFDictionarySetValue(dup_stock, CFSTR("displays"), dup_displays);
            context.profile.uuid = "00000000-0000-4000-8000-000000000001";
            view.displays = dup_displays;
            request.stock = dup_stock;
            request.primary_descriptor = dup_primary;
            assert(cl_info_encode_lab_response(&api, &view, &context, generation,
                                               &request, &data) == expected);
            assert(!data);
            assert(!state.receiver_initialized && !state.primary_displays &&
                   !state.secondary_descriptor && !state.profile);
            CFRelease(dup_stock);
            CFRelease(dup_displays);
            CFRelease(dup_primary);
            continue;
        } else if (mode == 6) {
            request.supported = 0;
            expected = CL_INFO_AUGMENT_CAPABILITY_NOT_ACCEPTED;
        }
        assert(cl_info_encode_lab_response(&api, &view, &context, generation,
                                           &request, &data) == expected);
        closing_view = NULL;
        if (expected == CL_INFO_AUGMENT_OK) {
            assert(data);
            CFDictionaryRef decoded = CFPropertyListCreateWithData(NULL, data,
                kCFPropertyListImmutable, NULL, NULL);
            assert(decoded);
            CFArrayRef list = CFDictionaryGetValue(decoded, CFSTR("displays"));
            assert(list && CFArrayGetCount(list) == 2 &&
                CFEqual(CFArrayGetValueAtIndex(list, 0), input.primary_descriptor));
            CFRelease(decoded);
            api.release(data);
        } else assert(!data);
        assert(!state.receiver_initialized && !state.primary_displays &&
               !state.secondary_descriptor && !state.profile);
        assert(CFDictionaryGetValue(stock, CFSTR("displays")) == displays);
        assert(CFArrayGetCount(displays) == 1);
        assert_api_balanced(created, released);
    }
}

#ifdef CL_PLAYPORT_HOST_JNI
#include <jni.h>

/* Opt-in, serialized host probe using the CF callbacks above. Only the local
 * receiver's own stock plist enters JNI. The test grant is never obtained
 * from a network request or used as proof of a peer capability. */
JNIEXPORT jbyteArray JNICALL Java_org_claritylink_lab_PublicationProbe_encode(
    JNIEnv *env, jobject self, jlong generation, jbyteArray stock_bytes, jint fps) {
    (void)self;
    if (!stock_bytes || generation <= 0) return NULL;
    jsize size = (*env)->GetArrayLength(env, stock_bytes);
    if (size <= 0 || size > 1024 * 1024) return NULL;
    CFMutableDataRef buffer = CFDataCreateMutable(NULL, size);
    if (!buffer) return NULL;
    CFDataSetLength(buffer, size);
    (*env)->GetByteArrayRegion(env, stock_bytes, 0, size,
        (jbyte *)CFDataGetMutableBytePtr(buffer));
    CFPropertyListRef stock = (*env)->ExceptionCheck(env) ? NULL :
        CFPropertyListCreateWithData(NULL, buffer, kCFPropertyListImmutable, NULL, NULL);
    CFRelease(buffer);
    if (!stock) return NULL;

    jbyteArray result = NULL;
    CFArrayRef list = is_dictionary(stock) ?
        CFDictionaryGetValue(stock, CFSTR("displays")) : NULL;
    if (list && is_array(list) && CFArrayGetCount(list) == 1) {
        CLReceiverDisplayState scoped = {0};
        CLReceiverDisplayOwnerContext context = {{
            "abcdefab-cdef-4abc-8def-abcdefabcdef", &kCFTypeDictionaryKeyCallBacks,
            &kCFTypeDictionaryValueCallBacks, &kCFTypeArrayCallBacks,
            CL_INFO_AUGMENT_POLICY_LAB_OWNER_DESCRIPTOR,
            CL_INFO_CAPABILITY_ALT_SCREEN_ACCEPTED}, &scoped};
        CLInfoSessionView view = {(uint64_t)generation, list, &context.profile};
        CLInfoLabResponse input = {stock, CFArrayGetValueAtIndex(list, 0),
            {100, 60, 800, 480, 80, 40, 640, 400}, fps, CL_RECEIVER_CAP_ALT_SCREEN,
            CL_RECEIVER_CAP_ALT_SCREEN, copy_info, encode_info};
        CLCFTypeRef data = NULL;
        int created = api_created, released = api_released;
        if (cl_info_encode_lab_response(&api, &view, &context, (uint64_t)generation,
                &input, &data) == CL_INFO_AUGMENT_OK) {
            CFIndex length = CFDataGetLength(data);
            if (length > 0 && length <= INT_MAX) {
                result = (*env)->NewByteArray(env, (jsize)length);
                if (result) (*env)->SetByteArrayRegion(env, result, 0, (jsize)length,
                    (const jbyte *)CFDataGetBytePtr(data));
            }
            api.release(data);
        }
        assert_api_balanced(created, released);
        assert(!scoped.receiver_initialized && !scoped.secondary_descriptor);
    }
    CFRelease(stock);
    return result;
}
#endif

static CLCFTypeRef immutable_copy(CLCFTypeRef draft) {
    CFPropertyListRef copy = CFPropertyListCreateDeepCopy(NULL, draft,
                                                         kCFPropertyListImmutable);
    if (copy) ++api_created;
    return copy;
}

static CLCFTypeRef retained_alias(CLCFTypeRef draft) {
    ++api_created;
    return CFRetain(draft);
}

static CLCFTypeRef failed_copy(CLCFTypeRef draft) {
    (void)draft;
    return NULL;
}

static CLCFTypeRef corrupt_copy(CLCFTypeRef draft) {
    CFMutableDictionaryRef bad = CFDictionaryCreateMutableCopy(NULL, 0, draft);
    CFDictionaryRemoveValue(bad, CFSTR("maxFPS"));
    CLCFTypeRef copy = immutable_copy(bad);
    CFRelease(bad);
    return copy;
}

static void test_offline_descriptor(CFArrayRef primary, const CLDisplayProfile *base) {
    CLDisplayProfile profile = *base;
    CLReceiverDisplayGeometry geometry = {100, 60, 800, 480, 80, 40, 640, 400};
    CLCFTypeRef result = primary;
    int created = api_created, released = api_released;
    CFPropertyListRef before = CFPropertyListCreateDeepCopy(NULL, primary,
                                                           kCFPropertyListImmutable);
    profile.capability_state = CL_INFO_CAPABILITY_UNNEGOTIATED;
    profile.augmentation_policy = CL_INFO_AUGMENT_POLICY_LAB_OWNER_DESCRIPTOR;
    int first_string = string_calls;
    assert(cl_lab_copy_validated_descriptor(&api, primary, &profile, &geometry,
        24, immutable_copy, &result) == CL_RECEIVER_DISPLAY_OK);
    assert(result && api_created - created == api_released - released + 1);
    int allocations = string_calls - first_string;
    geometry.logical_width_px = 1;
    assert(api.is_type111(CFDictionaryGetValue(result, CFSTR("type"))));
    int width = 0;
    assert(CFNumberGetValue(CFDictionaryGetValue(result, CFSTR("widthPixels")),
                            kCFNumberIntType, &width) && width == 800);
    api.release(result);
    assert(cl_lab_copy_validated_descriptor(&api, primary, &profile, &geometry,
        24, immutable_copy, &result) == CL_RECEIVER_DISPLAY_INVALID_GEOMETRY && !result);
    geometry.logical_width_px = 800;
    assert(cl_lab_copy_validated_descriptor(&api, primary, &profile, &geometry,
        -1, immutable_copy, &result) == CL_RECEIVER_DISPLAY_INVALID_GEOMETRY && !result);
    assert(allocations > 0);
    for (int i = 1; i <= allocations; ++i) {
        fail_string_at = string_calls + i;
        assert(cl_lab_copy_validated_descriptor(&api, primary, &profile, &geometry,
            24, immutable_copy, &result) != CL_RECEIVER_DISPLAY_OK && !result);
        assert_api_balanced(created, released);
    }
    fail_string_at = 0;
    CLLabImmutableCopy failures[] = {failed_copy, retained_alias, corrupt_copy};
    for (size_t i = 0; i < sizeof(failures) / sizeof(failures[0]); ++i) {
        assert(cl_lab_copy_validated_descriptor(&api, primary, &profile, &geometry,
            24, failures[i], &result) == CL_RECEIVER_DISPLAY_INVALID_ARGUMENT && !result);
        assert_api_balanced(created, released);
    }
    fail_array_create = 1;
    assert(cl_lab_copy_validated_descriptor(&api, primary, &profile, &geometry,
        24, immutable_copy, &result) == CL_RECEIVER_DISPLAY_INVALID_ARGUMENT && !result);
    fail_array_create = 0;
    CFMutableDictionaryRef conflict = CFDictionaryCreateMutableCopy(NULL, 0,
        CFArrayGetValueAtIndex(primary, 0));
    CFDictionarySetValue(conflict, CFSTR("uuid"), CFSTR("ABCDEFAB-CDEF-4ABC-8DEF-ABCDEFABCDEF"));
    const void *items[] = {conflict};
    CFArrayRef duplicates = CFArrayCreate(NULL, items, 1, &kCFTypeArrayCallBacks);
    assert(cl_lab_copy_validated_descriptor(&api, duplicates, &profile, &geometry,
        24, immutable_copy, &result) == CL_RECEIVER_DISPLAY_DUPLICATE && !result);
    CFRelease(duplicates);
    CFRelease(conflict);
    profile.augmentation_policy = CL_INFO_AUGMENT_POLICY_DISABLED;
    assert(cl_lab_copy_validated_descriptor(&api, primary, &profile, &geometry,
        24, immutable_copy, &result) == CL_RECEIVER_DISPLAY_INVALID_ARGUMENT && !result);
    assert(CFEqual(before, primary));
    CFRelease(before);
    assert_api_balanced(created, released);
}

static void test_lab_owner_descriptor(CFArrayRef primary,
                                      CFDictionaryRef duplicate_descriptor,
                                      const CLDisplayProfile *accepted) {
    const uint64_t generation = ((uint64_t)1 << 32) + 65;
    CLReceiverDisplayState state = {0};
    CLReceiverDisplayOwnerContext context = {0};
    CLInfoSessionView owner = {generation, primary, &context.profile};
    CLCFTypeRef primary_descriptor = CFArrayGetValueAtIndex(primary, 0);
    void *out = NULL;
    CFArrayRef augmented;
    CFDictionaryRef secondary;
    int created_before, released_before;

    context.profile = *accepted;
    context.profile.augmentation_policy =
        CL_INFO_AUGMENT_POLICY_LAB_OWNER_DESCRIPTOR;
    context.state = &state;
    owner.profile = &context.profile;
    owner_test_state = &state;
    owner_test_generation = generation;
    assert(cl_receiver_display_state_init(&state) == CL_RECEIVER_DISPLAY_OK);
    assert(cl_receiver_display_begin_session(&state, &api, generation, primary,
        primary_descriptor, &context.profile) == CL_RECEIVER_DISPLAY_OK);
    assert(cl_receiver_display_set_geometry(&state, generation,
        &(CLReceiverDisplayGeometry){100, 60, 800, 480, 799, 0, 2, 480}) ==
        CL_RECEIVER_DISPLAY_INVALID_GEOMETRY);
    /* A rejected lab descriptor must leave this generation retryable. */
    const CLReceiverDisplayGeometry rejected[] = {
        {1001, 60, 800, 480, 0, 0, 800, 480},
        {100, 1001, 800, 480, 0, 0, 800, 480},
        {100, 60, 4097, 480, 0, 0, 800, 480},
        {100, 60, 800, 4097, 0, 0, 800, 480},
        {100, 60, 800, 480, 1, 0, INT32_MAX, 480},
    };
    for (size_t i = 0; i < sizeof(rejected) / sizeof(rejected[0]); ++i) {
        assert(cl_receiver_display_set_geometry(&state, generation, &rejected[i]) ==
               CL_RECEIVER_DISPLAY_INVALID_GEOMETRY);
        assert(!state.geometry_initialized);
    }
    assert(!state.geometry_initialized);
    assert(cl_receiver_display_set_geometry(&state, generation,
        &(CLReceiverDisplayGeometry){100, 60, 800, 480, 80, 40, 640, 400}) ==
        CL_RECEIVER_DISPLAY_OK);
    assert(cl_receiver_display_set_capabilities(&state, generation,
        CL_RECEIVER_CAP_ALT_SCREEN, 0) == CL_RECEIVER_DISPLAY_OK);
    assert(cl_receiver_display_register_secondary(&state, &api, &owner,
        generation, NULL, NULL) == CL_RECEIVER_DISPLAY_NOT_ACCEPTED);
    assert(cl_info_copy_session_displays_with_owner_context(
        &api, &owner, &context, generation, primary, NULL, NULL, &out) !=
        CL_INFO_AUGMENT_OK && !out && !state.secondary_descriptor);
    assert(cl_receiver_display_set_capabilities(&state, generation,
        CL_RECEIVER_CAP_ALT_SCREEN, CL_RECEIVER_CAP_ALT_SCREEN) ==
        CL_RECEIVER_DISPLAY_OK);

    assert(cl_receiver_display_register_secondary(&state, &api, &owner,
        generation, NULL, NULL) == CL_RECEIVER_DISPLAY_INVALID_GEOMETRY);
    assert(cl_receiver_display_set_lab_max_fps(&state, generation - 1, 24) ==
           CL_RECEIVER_DISPLAY_STALE_GENERATION);
    assert(cl_receiver_display_set_lab_max_fps(&state, generation, 121) ==
           CL_RECEIVER_DISPLAY_INVALID_GEOMETRY);
    assert(cl_receiver_display_set_lab_max_fps(&state, generation, 24) ==
           CL_RECEIVER_DISPLAY_OK);
    CLInfoSessionView unauthorized = {generation, primary, accepted};
    assert(cl_receiver_display_register_secondary(&state, &api, &unauthorized,
        generation, NULL, NULL) == CL_RECEIVER_DISPLAY_NOT_ACCEPTED);
    assert(cl_receiver_display_register_secondary(&state, &api, &owner,
        generation - 1, NULL, NULL) == CL_RECEIVER_DISPLAY_STALE_GENERATION);
    assert(!state.secondary_descriptor);
    assert(cl_receiver_display_set_lab_max_fps(&state, generation, 30) ==
           CL_RECEIVER_DISPLAY_INVALID_STATE);
    created_before = api_created;
    released_before = api_released;
    assert(cl_info_copy_session_displays_with_owner_context(
        &api, &owner, &context, generation, primary, NULL, NULL, &out) ==
        CL_INFO_AUGMENT_OK && out);
    augmented = (CFArrayRef)out;
    assert(CFArrayGetCount(augmented) == CFArrayGetCount(primary) + 1);
    assert(CFArrayGetValueAtIndex(augmented, 0) == primary_descriptor);
    assert(state.primary_descriptor == primary_descriptor);
    assert(state.secondary_descriptor == CFArrayGetValueAtIndex(
        augmented, CFArrayGetCount(augmented) - 1));
    secondary = (CFDictionaryRef)state.secondary_descriptor;
    CLDisplayProfile offline = context.profile;
    offline.capability_state = CL_INFO_CAPABILITY_UNNEGOTIATED;
    CLCFTypeRef independently_built = NULL;
    assert(cl_lab_copy_validated_descriptor(&api, primary, &offline,
        &state.secondary_geometry, 24, immutable_copy, &independently_built) ==
        CL_RECEIVER_DISPLAY_OK);
    assert(independently_built != secondary && CFEqual(secondary, independently_built));
    api.release(independently_built);
    assert(state.secondary_descriptor == secondary);

    CFMutableDictionaryRef stock = CFDictionaryCreateMutable(NULL, 0,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFDictionarySetValue(stock, CFSTR("displays"), primary);
    CFDictionarySetValue(stock, CFSTR("name"), CFSTR("unchanged"));
    void *response = NULL;
    assert(cl_info_copy_lab_server_info(&api, &owner, &context, generation,
        stock, copy_info, &response) == CL_INFO_AUGMENT_OK);
    assert(CFDictionaryGetValue(stock, CFSTR("displays")) == primary);
    assert(CFEqual(CFDictionaryGetValue(response, CFSTR("displays")), augmented));
    if (getenv("CL_TEST_PLIST")) {
        CFDataRef wire = serialize(response);
        FILE *f = fopen(getenv("CL_TEST_PLIST"), "wb");
        assert(f && wire);
        size_t size = (size_t)CFDataGetLength(wire);
        assert(fwrite(CFDataGetBytePtr(wire), 1, size, f) == size);
        assert(fclose(f) == 0);
        CFRelease(wire);
    }
    api.release(response);
    fail_dictionary_set_at = dictionary_set_calls + 1;
    assert(cl_info_copy_lab_server_info(&api, &owner, &context, generation,
        stock, copy_info, &response) == CL_INFO_AUGMENT_DICTIONARY_FAILED && !response);
    fail_dictionary_set_at = 0;
    assert(CFDictionaryGetValue(stock, CFSTR("displays")) == primary);
    assert(CFNumberGetValue(CFDictionaryGetValue(secondary, CFSTR("type")),
        kCFNumberSInt64Type, &(int64_t){0}));
    {
        int64_t type = 0, width = 0, height = 0;
        assert(CFNumberGetValue(CFDictionaryGetValue(secondary, CFSTR("type")),
            kCFNumberSInt64Type, &type) && type == 111);
        assert(CFNumberGetValue(CFDictionaryGetValue(secondary, CFSTR("widthPixels")),
            kCFNumberSInt64Type, &width) && width == 800);
        assert(CFNumberGetValue(CFDictionaryGetValue(secondary, CFSTR("heightPixels")),
            kCFNumberSInt64Type, &height) && height == 480);
        assert(CFNumberGetValue(CFDictionaryGetValue(secondary, CFSTR("widthPhysical")),
            kCFNumberSInt64Type, &width) && width == 100);
        assert(CFNumberGetValue(CFDictionaryGetValue(secondary, CFSTR("heightPhysical")),
            kCFNumberSInt64Type, &height) && height == 60);
        assert(CFNumberGetValue(CFDictionaryGetValue(secondary, CFSTR("initialViewArea")),
            kCFNumberSInt64Type, &width) && width == 0);
        {
            CFArrayRef areas = (CFArrayRef)CFDictionaryGetValue(secondary,
                CFSTR("viewAreas"));
            CFDictionaryRef area, safe_area;
            assert(areas && CFArrayGetCount(areas) == 1);
            area = (CFDictionaryRef)CFArrayGetValueAtIndex(areas, 0);
            safe_area = (CFDictionaryRef)CFDictionaryGetValue(area,
                CFSTR("safeArea"));
            assert(area && safe_area);
            assert(CFNumberGetValue(CFDictionaryGetValue(area,
                CFSTR("originXPixels")), kCFNumberSInt64Type, &width) && width == 0);
            assert(CFNumberGetValue(CFDictionaryGetValue(area,
                CFSTR("originYPixels")), kCFNumberSInt64Type, &height) && height == 0);
            assert(CFNumberGetValue(CFDictionaryGetValue(safe_area,
                CFSTR("originXPixels")), kCFNumberSInt64Type, &width) && width == 80);
            assert(CFNumberGetValue(CFDictionaryGetValue(safe_area,
                CFSTR("originYPixels")), kCFNumberSInt64Type, &height) && height == 40);
            assert(CFNumberGetValue(CFDictionaryGetValue(safe_area,
                CFSTR("widthPixels")), kCFNumberSInt64Type, &width) && width == 640);
            assert(CFNumberGetValue(CFDictionaryGetValue(safe_area,
                CFSTR("heightPixels")), kCFNumberSInt64Type, &height) && height == 400);
        }
        assert(CFEqual(CFDictionaryGetValue(secondary, CFSTR("uuid")),
            CFSTR("abcdefab-cdef-4abc-8def-abcdefabcdef")));
    }
    api.release(out);

    out = NULL;
    assert(cl_info_copy_session_displays_with_owner_context(
        &api, &owner, &context, generation, primary, NULL, NULL, &out) ==
        CL_INFO_AUGMENT_OK && out);
    assert(CFArrayGetCount(out) == CFArrayGetCount(primary) + 1);
    assert(state.lifecycle == CL_RECEIVER_DISPLAY_SECONDARY_REGISTERED);
    api.release(out);
    assert(api_created - created_before == api_released - released_before + 1);

    CLCFAPI reentrant = api;
    reentrant.equal = compare_and_withdraw;
    assert(cl_receiver_display_register_secondary(&state, &reentrant, &owner,
        generation, NULL, NULL) == CL_RECEIVER_DISPLAY_STALE_GENERATION);
    assert(!state.secondary_descriptor && !state.deferred_release_descriptor &&
           !state.advertisement_in_progress && state.primary_descriptor == primary_descriptor);
    assert(api_created - created_before == api_released - released_before);
    assert(cl_receiver_display_register_secondary(&state, &api, &owner, generation,
        NULL, NULL) == CL_RECEIVER_DISPLAY_OK);
    assert(cl_receiver_display_withdraw_secondary(&state, &api, generation) ==
        CL_RECEIVER_DISPLAY_OK);
    assert(!state.secondary_descriptor &&
           state.lifecycle == CL_RECEIVER_DISPLAY_CAPABILITIES_READY &&
           state.primary_descriptor == primary_descriptor);
    assert(cl_info_copy_lab_server_info(&api, &owner, &context, generation,
        stock, copy_info, &response) == CL_INFO_AUGMENT_STALE_SESSION && !response);
    assert(!state.secondary_descriptor);
    CFRelease(stock);
    assert(cl_receiver_display_set_capabilities(&state, generation,
        CL_RECEIVER_CAP_ALT_SCREEN, 0) == CL_RECEIVER_DISPLAY_OK);
    out = (void *)primary;
    assert(cl_info_copy_session_displays_with_owner_context(
        &api, &owner, &context, generation, primary, NULL, NULL, &out) ==
        CL_INFO_AUGMENT_CAPABILITY_NOT_ACCEPTED && !out);
    assert(!state.secondary_descriptor &&
           state.primary_descriptor == primary_descriptor);
    assert(cl_receiver_display_end_session(&state, &api, generation) ==
        CL_RECEIVER_DISPLAY_OK);

    for (int constructing = 0; constructing <= 1; ++constructing) {
        /* End during revalidation or during construction of the view array. */
        owner.generation = generation + 1 + constructing;
        owner_test_generation = owner.generation;
        assert(cl_receiver_display_begin_session(&state, &api, owner.generation,
            primary, primary_descriptor, &context.profile) == CL_RECEIVER_DISPLAY_OK);
        assert(cl_receiver_display_set_geometry(&state, owner.generation,
            &(CLReceiverDisplayGeometry){100, 60, 800, 480, 80, 40, 640, 400}) ==
            CL_RECEIVER_DISPLAY_OK);
        assert(cl_receiver_display_set_capabilities(&state, owner.generation,
            CL_RECEIVER_CAP_ALT_SCREEN, CL_RECEIVER_CAP_ALT_SCREEN) == CL_RECEIVER_DISPLAY_OK);
        assert(cl_receiver_display_set_lab_max_fps(&state, owner.generation, 24) ==
            CL_RECEIVER_DISPLAY_OK);
        if (!constructing) {
            assert(cl_receiver_display_register_secondary(&state, &api, &owner,
                owner.generation, NULL, NULL) == CL_RECEIVER_DISPLAY_OK);
        }
        reentrant = api;
        reentrant.array_get_count = constructing ? count_new_array_and_end : count_and_end_session;
        assert(cl_receiver_display_register_secondary(&state, &reentrant, &owner,
            owner.generation, NULL, NULL) == CL_RECEIVER_DISPLAY_STALE_GENERATION);
        assert(!state.receiver_initialized && !state.primary_displays &&
               !state.secondary_descriptor && !state.deferred_release_descriptor &&
               !state.advertisement_in_progress);
        assert(api_created - created_before == api_released - released_before);
    }

    {
        CLReceiverDisplayState duplicate_state = {0};
        CLReceiverDisplayOwnerContext duplicate_context = {0};
        CFMutableArrayRef duplicate_displays = CFArrayCreateMutable(
            kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
        const uint64_t duplicate_generation = generation + 1;
        CLInfoSessionView duplicate_owner;
        assert(duplicate_displays);
        CFArrayAppendValue(duplicate_displays, duplicate_descriptor);
        duplicate_context.profile = context.profile;
        duplicate_context.state = &duplicate_state;
        duplicate_owner.generation = duplicate_generation;
        duplicate_owner.displays = duplicate_displays;
        duplicate_owner.profile = &duplicate_context.profile;
        assert(cl_receiver_display_state_init(&duplicate_state) ==
            CL_RECEIVER_DISPLAY_OK);
        assert(cl_receiver_display_begin_session(&duplicate_state, &api,
            duplicate_generation, duplicate_displays, duplicate_descriptor,
            &duplicate_context.profile) == CL_RECEIVER_DISPLAY_OK);
        assert(cl_receiver_display_set_geometry(&duplicate_state,
            duplicate_generation,
            &(CLReceiverDisplayGeometry){100, 60, 800, 480, 0, 0, 800, 480}) ==
            CL_RECEIVER_DISPLAY_OK);
        assert(cl_receiver_display_set_lab_max_fps(&duplicate_state, duplicate_generation, 24)
               == CL_RECEIVER_DISPLAY_OK);
        assert(cl_receiver_display_set_capabilities(&duplicate_state,
            duplicate_generation, CL_RECEIVER_CAP_ALT_SCREEN,
            CL_RECEIVER_CAP_ALT_SCREEN) == CL_RECEIVER_DISPLAY_OK);
        assert(cl_receiver_display_register_secondary(&duplicate_state, &api,
            &duplicate_owner, duplicate_generation, NULL, NULL) ==
            CL_RECEIVER_DISPLAY_DUPLICATE);
        assert(!duplicate_state.secondary_descriptor &&
            duplicate_state.lifecycle == CL_RECEIVER_DISPLAY_CAPABILITIES_READY);
        assert(cl_receiver_display_end_session(&duplicate_state, &api,
            duplicate_generation) == CL_RECEIVER_DISPLAY_OK);
        CFRelease(duplicate_displays);
    }
}

int main(void) {
    const char *candidate_uuid = "abcdefab-cdef-4abc-8def-abcdefabcdef";
    CFMutableDictionaryRef primary = CFDictionaryCreateMutable(
        kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks,
        &kCFTypeDictionaryValueCallBacks);
    CFMutableDictionaryRef owner_secondary = CFDictionaryCreateMutable(
        kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks,
        &kCFTypeDictionaryValueCallBacks);
    CFMutableArrayRef displays = CFArrayCreateMutable(
        kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
    CFMutableArrayRef receiver_displays = CFArrayCreateMutable(
        kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
    CFMutableDictionaryRef failed_server_info = CFDictionaryCreateMutable(
        kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks,
        &kCFTypeDictionaryValueCallBacks);
    CFMutableArrayRef failed_displays = CFArrayCreateMutable(
        kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
    CFMutableDictionaryRef server_info = CFDictionaryCreateMutable(
        kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks,
        &kCFTypeDictionaryValueCallBacks);
    CFMutableArrayRef factory_only = CFArrayCreateMutable(
        kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
    CFStringRef uuid_key = CFSTR("uuid");
    CFStringRef pixels_key = CFSTR("widthPixels");
    CFNumberRef primary_identifier = CFNumberCreate(
        kCFAllocatorDefault, kCFNumberSInt64Type, &(int64_t){0x5eed});
    CFNumberRef width = CFNumberCreate(
        kCFAllocatorDefault, kCFNumberSInt64Type, &(int64_t){1280});
    CFNumberRef height = CFNumberCreate(
        kCFAllocatorDefault, kCFNumberSInt64Type, &(int64_t){720});
    CFNumberRef secondary_type = CFNumberCreate(
        kCFAllocatorDefault, kCFNumberSInt64Type, &(int64_t){111});
    CFStringRef secondary_uuid = CFSTR("01234567-89ab-4cde-8fab-0123456789ab");
    CFDataRef factory_before, augmented_data, factory_after;
    CFErrorRef error = NULL;
    CFPropertyListRef roundtrip;
    CLDisplayProfile zero_profile = {0};
    CLDisplayProfile profile = {
        candidate_uuid, &kCFTypeDictionaryKeyCallBacks,
        &kCFTypeDictionaryValueCallBacks, &kCFTypeArrayCallBacks,
        CL_INFO_AUGMENT_POLICY_SYNTHETIC_TYPE111,
        CL_INFO_CAPABILITY_UNNEGOTIATED
    };
    void *augmented = NULL, *failed_augmented = NULL;
    CLCFMutableDictionaryRef candidate = NULL;
    CFStringRef type_key = CFSTR("type");
    CFStringRef candidate_uuid_value;
    CFNumberRef type_value;
    int64_t type_number = 0;
    int status, i, created_before, released_before;
    int api_start_created, api_start_released;

    assert(primary && displays && receiver_displays && failed_server_info &&
           failed_displays && server_info && factory_only &&
           primary_identifier && width && height && secondary_type &&
           owner_secondary);
    CFDictionarySetValue(primary, uuid_key, primary_identifier);
    CFDictionarySetValue(primary, pixels_key, width);
    CFArrayAppendValue(displays, primary);
    CFArrayAppendValue(receiver_displays, primary);
    CFArrayAppendValue(failed_displays, primary);
    CFArrayAppendValue(factory_only, primary);
    CFDictionarySetValue(owner_secondary, CFSTR("type"), secondary_type);
    CFDictionarySetValue(owner_secondary, uuid_key, secondary_uuid);
    CFDictionarySetValue(owner_secondary, pixels_key, width);
    CFDictionarySetValue(owner_secondary, CFSTR("heightPixels"), height);
    CFDictionarySetValue(server_info, CFSTR("displays"), receiver_displays);
    CFDictionarySetValue(failed_server_info, CFSTR("displays"), failed_displays);
    factory_before = serialize(displays);
    assert(factory_before);
    api_start_created = api_created; api_start_released = api_released;

    profile.augmentation_policy = CL_INFO_AUGMENT_POLICY_DISABLED;
    status = cl_info_create_type111_candidate(&api, displays, &profile,
                                               &candidate);
    assert(status == CL_INFO_AUGMENT_DISABLED && !candidate);
    status = cl_info_create_type111_candidate(&api, displays, &zero_profile,
                                               &candidate);
    assert(status == CL_INFO_AUGMENT_DISABLED && !candidate);
    status = cl_info_create_augmented_displays(&api, displays, &profile,
                                                &failed_augmented);
    assert(status == CL_INFO_AUGMENT_DISABLED && !failed_augmented);
    status = cl_info_augment_server_info(&api, server_info, &profile);
    assert(status == CL_INFO_AUGMENT_DISABLED &&
           CFArrayGetCount(receiver_displays) == 1);
    assert_api_balanced(api_start_created, api_start_released);
    profile.augmentation_policy = (CLInfoAugmentPolicy)3;
    status = cl_info_create_type111_candidate(&api, displays, &profile,
                                               &candidate);
    assert(status == CL_INFO_AUGMENT_INVALID_ARGUMENT && !candidate);
    profile.augmentation_policy = CL_INFO_AUGMENT_POLICY_SYNTHETIC_TYPE111;

    created_before = api_created; released_before = api_released;
    status = cl_info_create_augmented_displays(&api, displays, &profile,
                                                &failed_augmented);
    assert(status == CL_INFO_AUGMENT_CAPABILITY_NOT_ACCEPTED &&
           !failed_augmented);
    assert(CFArrayGetCount(displays) == 1);
    assert_api_balanced(created_before, released_before);

    status = cl_info_augment_server_info(&api, server_info, &profile);
    assert(status == CL_INFO_AUGMENT_CAPABILITY_NOT_ACCEPTED);
    assert(CFDictionaryGetValue(server_info, CFSTR("displays")) ==
           receiver_displays);
    assert(CFArrayGetCount(receiver_displays) == 1);
    assert_api_balanced(created_before, released_before);

    profile.capability_state = (CLInfoCapabilityState)2;
    status = cl_info_augment_server_info(&api, server_info, &profile);
    assert(status == CL_INFO_AUGMENT_INVALID_ARGUMENT);
    assert(CFDictionaryGetValue(server_info, CFSTR("displays")) ==
           receiver_displays);
    profile.capability_state = CL_INFO_CAPABILITY_ALT_SCREEN_ACCEPTED;
    test_session_handoff(receiver_displays, displays, &profile);
    test_owner_descriptor(receiver_displays, owner_secondary, &profile);
    test_offline_descriptor(receiver_displays, &profile);
    test_lab_owner_descriptor(receiver_displays, owner_secondary, &profile);
    test_scoped_publication(server_info, failed_displays, &profile);

    {
        CFMutableDictionaryRef no_primary = CFDictionaryCreateMutable(
            kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks,
            &kCFTypeDictionaryValueCallBacks);
        CFMutableArrayRef empty_displays = CFArrayCreateMutable(
            kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
        assert(no_primary && empty_displays);
        CFDictionarySetValue(no_primary, CFSTR("other"), CFSTR("unchanged"));
        created_before = api_created; released_before = api_released;
        status = cl_info_augment_server_info(&api, no_primary, &profile);
        assert(status == CL_INFO_AUGMENT_INVALID_ARGUMENT);
        assert(!CFDictionaryGetValue(no_primary, CFSTR("displays")));
        assert_api_balanced(created_before, released_before);

        status = cl_info_create_augmented_displays(
            &api, empty_displays, &profile, &failed_augmented);
        assert(status == CL_INFO_AUGMENT_INVALID_ARGUMENT && !failed_augmented);
        assert(api_created == created_before + 1);

        CFDictionarySetValue(no_primary, CFSTR("displays"), empty_displays);
        status = cl_info_augment_server_info(&api, no_primary, &profile);
        assert(status == CL_INFO_AUGMENT_INVALID_ARGUMENT);
        assert(CFDictionaryGetValue(no_primary, CFSTR("displays")) == empty_displays);
        assert(CFArrayGetCount(empty_displays) == 0);
        assert(CFDictionaryGetCount(no_primary) == 2);
        assert(CFEqual(CFDictionaryGetValue(no_primary, CFSTR("other")),
                       CFSTR("unchanged")));
        assert_api_balanced(created_before, released_before);
        CFRelease(empty_displays);
        CFRelease(no_primary);
    }

    created_before = api_created; released_before = api_released;
    status = cl_info_augment_server_info(&api, server_info, &profile);
    assert(status == CL_INFO_AUGMENT_OK);
    assert(CFArrayGetCount(receiver_displays) == 1);
    assert(CFDictionaryGetValue(server_info, CFSTR("displays")) !=
           receiver_displays);
    {
        CFArrayRef installed_displays = (CFArrayRef)CFDictionaryGetValue(
            server_info, CFSTR("displays"));
        assert(installed_displays && CFArrayGetCount(installed_displays) == 2);
        assert(CFArrayGetValueAtIndex(installed_displays, 0) == primary);
        candidate = (CLCFMutableDictionaryRef)CFArrayGetValueAtIndex(
            installed_displays, 1);
    }
    assert_primary_unchanged(primary, primary_identifier);
    assert(candidate != primary && CFDictionaryGetValue(candidate, type_key));
    type_value = CFDictionaryGetValue(candidate, type_key);
    assert(CFNumberGetValue(type_value, kCFNumberSInt64Type, &type_number));
    assert(type_number == 111);
    augmented_data = serialize((CFTypeRef)server_info);
    assert(augmented_data);
    roundtrip = CFPropertyListCreateWithData(
        kCFAllocatorDefault, augmented_data, kCFPropertyListImmutable, NULL, &error);
    assert(roundtrip && !error &&
           CFGetTypeID(roundtrip) == CFDictionaryGetTypeID());
    {
        CFArrayRef roundtrip_displays = (CFArrayRef)CFDictionaryGetValue(
            (CFDictionaryRef)roundtrip, CFSTR("displays"));
        assert(roundtrip_displays && CFArrayGetCount(roundtrip_displays) == 2);
        assert(CFEqual(CFArrayGetValueAtIndex(roundtrip_displays, 0), primary));
        assert_primary_unchanged(CFArrayGetValueAtIndex(roundtrip_displays, 0),
                                 primary_identifier);
    }
    CFRelease(roundtrip);
    CFRelease(augmented_data);
    assert(CFArrayGetCount(receiver_displays) == 1);
    assert_api_balanced(created_before, released_before);

    profile.augmentation_policy = CL_INFO_AUGMENT_POLICY_DISABLED;
    status = cl_info_augment_server_info(&api, server_info, &profile);
    assert(status == CL_INFO_AUGMENT_DISABLED &&
           CFArrayGetCount(receiver_displays) == 1);
    profile.augmentation_policy = CL_INFO_AUGMENT_POLICY_SYNTHETIC_TYPE111;

    created_before = api_created; released_before = api_released;
    fail_dictionary_set_at = dictionary_set_calls + 3;
    status = cl_info_augment_server_info(&api, failed_server_info, &profile);
    fail_dictionary_set_at = 0;
    assert(status == CL_INFO_AUGMENT_DICTIONARY_FAILED);
    assert(CFArrayGetCount(failed_displays) == 1);
    assert(CFDictionaryGetValue(failed_server_info, CFSTR("displays")) ==
           failed_displays);
    assert_api_balanced(created_before, released_before);
    assert_primary_unchanged(primary, primary_identifier);

    created_before = api_created; released_before = api_released;
    array_create_calls = 0;
    fail_array_create_at = 2; /* fail the retained-original guard array */
    status = cl_info_augment_server_info(&api, failed_server_info, &profile);
    fail_array_create_at = 0;
    assert(status == CL_INFO_AUGMENT_ALLOCATION_FAILED);
    assert(CFDictionaryGetValue(failed_server_info, CFSTR("displays")) ==
           failed_displays);
    assert(CFArrayGetCount(failed_displays) == 1);
    assert_api_balanced(created_before, released_before);

    created_before = api_created; released_before = api_released;
    array_append_calls = 0;
    fail_array_append_at = 3; /* fail the retained-original guard append */
    status = cl_info_augment_server_info(&api, failed_server_info, &profile);
    fail_array_append_at = 0;
    assert(status == CL_INFO_AUGMENT_APPEND_FAILED);
    assert(CFDictionaryGetValue(failed_server_info, CFSTR("displays")) ==
           failed_displays);
    assert(CFArrayGetCount(failed_displays) == 1);
    assert_api_balanced(created_before, released_before);

    {
        CFMutableDictionaryRef sole_owner_server_info = CFDictionaryCreateMutable(
            kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks,
            &kCFTypeDictionaryValueCallBacks);
        CFMutableArrayRef sole_owner_displays = CFArrayCreateMutable(
            kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
        CFArrayRef restored_displays;
        assert(sole_owner_server_info && sole_owner_displays);
        CFArrayAppendValue(sole_owner_displays, primary);
        CFDictionarySetValue(sole_owner_server_info, CFSTR("displays"),
                             sole_owner_displays);
        CFRelease(sole_owner_displays);

        /* Fail the post-insert verification. The server-info dictionary is
         * the sole owner of the original array before the helper runs. */
        equal_calls = 0;
        fail_equal_at = 3;
        created_before = api_created; released_before = api_released;
        status = cl_info_augment_server_info(
            &api, sole_owner_server_info, &profile);
        fail_equal_at = 0;
        assert(status == CL_INFO_AUGMENT_DICTIONARY_FAILED);
        restored_displays = (CFArrayRef)CFDictionaryGetValue(
            sole_owner_server_info, CFSTR("displays"));
        assert(restored_displays && CFArrayGetCount(restored_displays) == 1);
        assert(CFArrayGetValueAtIndex(restored_displays, 0) == primary);
        assert_primary_unchanged(primary, primary_identifier);
        assert_api_balanced(created_before, released_before);
        CFRelease(sole_owner_server_info);
    }

    created_before = api_created; released_before = api_released;
    status = cl_info_create_augmented_displays(&api, displays, &profile,
                                                &augmented);
    assert(status == CL_INFO_AUGMENT_OK && augmented);
    assert(api_created - created_before == api_released - released_before + 1);
    assert(CFArrayGetCount(displays) == 1);
    assert(CFArrayGetCount((CFArrayRef)augmented) == 2);
    assert_primary_unchanged(primary, primary_identifier);

    candidate = (CLCFMutableDictionaryRef)CFArrayGetValueAtIndex(
        (CFArrayRef)augmented, 1);
    type_value = CFDictionaryGetValue(candidate, type_key);
    assert(type_value && CFNumberGetValue(type_value, kCFNumberSInt64Type,
                                           &type_number));
    assert(type_number == 111);
    candidate_uuid_value = CFStringCreateWithCString(
        kCFAllocatorDefault, candidate_uuid, kCFStringEncodingUTF8);
    assert(candidate_uuid_value);
    assert(CFEqual(CFDictionaryGetValue(candidate, uuid_key),
                   candidate_uuid_value));
    CFRelease(candidate_uuid_value);

    augmented_data = serialize((CFTypeRef)augmented);
    assert(augmented_data);
    roundtrip = CFPropertyListCreateWithData(
        kCFAllocatorDefault, augmented_data, kCFPropertyListImmutable, NULL, &error);
    assert(roundtrip && !error);
    assert(CFGetTypeID(roundtrip) == CFArrayGetTypeID());
    assert(CFArrayGetCount((CFArrayRef)roundtrip) == 2);
    assert_primary_unchanged(CFArrayGetValueAtIndex((CFArrayRef)roundtrip, 0),
                             primary_identifier);
    assert(CFEqual(CFArrayGetValueAtIndex((CFArrayRef)roundtrip, 0), primary));

    created_before = api_created; released_before = api_released;
    status = cl_info_create_type111_candidate(
        &api, augmented, &profile, &candidate);
    assert(status == CL_INFO_AUGMENT_DUPLICATE_AUXILIARY && !candidate);
    assert_api_balanced(created_before, released_before);

    {
        CFMutableDictionaryRef uppercase_descriptor = CFDictionaryCreateMutable(
            kCFAllocatorDefault, 1, &kCFTypeDictionaryKeyCallBacks,
            &kCFTypeDictionaryValueCallBacks);
        CFMutableArrayRef uppercase_displays = CFArrayCreateMutable(
            kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
        CFStringRef uppercase_uuid = CFSTR("ABCDEFAB-CDEF-4ABC-8DEF-ABCDEFABCDEF");
        assert(uppercase_descriptor && uppercase_displays);
        CFDictionarySetValue(uppercase_descriptor, uuid_key, uppercase_uuid);
        CFArrayAppendValue(uppercase_displays, uppercase_descriptor);
        status = cl_info_create_type111_candidate(
            &api, uppercase_displays, &profile, &candidate);
        assert(status == CL_INFO_AUGMENT_DUPLICATE_AUXILIARY && !candidate);
        CFRelease(uppercase_displays);
        CFRelease(uppercase_descriptor);
    }

    callbacks_retain = 0;
    status = cl_info_create_type111_candidate(&api, displays, &profile,
                                               &candidate);
    assert(status == CL_INFO_AUGMENT_INVALID_ARGUMENT && !candidate);
    status = cl_info_create_augmented_displays(&api, displays, &profile,
                                                &failed_augmented);
    assert(status == CL_INFO_AUGMENT_INVALID_ARGUMENT && !failed_augmented);
    callbacks_retain = 1;

    profile.uuid = "invalid";
    created_before = api_created; released_before = api_released;
    status = cl_info_create_type111_candidate(&api, displays, &profile,
                                               &candidate);
    assert(status == CL_INFO_AUGMENT_INVALID_UUID && !candidate);
    assert_api_balanced(created_before, released_before);
    profile.uuid = "x";
    status = cl_info_create_type111_candidate(&api, displays, &profile,
                                               &candidate);
    assert(status == CL_INFO_AUGMENT_INVALID_UUID && !candidate);
    profile.uuid = "";
    status = cl_info_create_type111_candidate(&api, displays, &profile,
                                               &candidate);
    assert(status == CL_INFO_AUGMENT_INVALID_UUID && !candidate);
    profile.uuid = "00000000-0000-0000-0000-000000000000";
    status = cl_info_create_type111_candidate(&api, displays, &profile,
                                               &candidate);
    assert(status == CL_INFO_AUGMENT_INVALID_UUID && !candidate);
    profile.uuid = "abcdefab-cdef-0abc-8def-abcdefabcdef";
    status = cl_info_create_type111_candidate(&api, displays, &profile,
                                               &candidate);
    assert(status == CL_INFO_AUGMENT_INVALID_UUID && !candidate);
    profile.uuid = "abcdefab-cdef-4abc-7def-abcdefabcdef";
    status = cl_info_create_type111_candidate(&api, displays, &profile,
                                               &candidate);
    assert(status == CL_INFO_AUGMENT_INVALID_UUID && !candidate);
    profile.uuid = "ABCDEFAB-CDEF-4ABC-8DEF-ABCDEFABCDEF";
    status = cl_info_create_type111_candidate(&api, displays, &profile,
                                               &candidate);
    assert(status == CL_INFO_AUGMENT_INVALID_UUID && !candidate);
    profile.uuid = candidate_uuid;

    {
        CLCFAPI incomplete = api;
        incomplete.string_create_utf8 = NULL;
        status = cl_info_create_type111_candidate(&incomplete, displays,
                                                   &profile, &candidate);
        assert(status == CL_INFO_AUGMENT_INVALID_ARGUMENT && !candidate);
    }
    status = cl_info_create_type111_candidate(&api, primary, &profile,
                                               &candidate);
    assert(status == CL_INFO_AUGMENT_INVALID_ARGUMENT && !candidate);

    for (i = 1; i <= 3; ++i) {
        string_calls = 0;
        fail_string_at = i;
        candidate = NULL;
        created_before = api_created; released_before = api_released;
        status = cl_info_create_type111_candidate(&api, factory_only, &profile,
                                                   &candidate);
        assert(status == CL_INFO_AUGMENT_ALLOCATION_FAILED && !candidate);
        assert_api_balanced(created_before, released_before);
        assert(CFArrayGetCount(factory_only) == 1);
    }
    fail_string_at = 0;
    string_calls = 0;
    fail_number_create = 1;
    created_before = api_created; released_before = api_released;
    status = cl_info_create_type111_candidate(&api, factory_only, &profile,
                                               &candidate);
    assert(status == CL_INFO_AUGMENT_ALLOCATION_FAILED && !candidate);
    assert_api_balanced(created_before, released_before);
    fail_number_create = 0;

    fail_dictionary_create = 1;
    created_before = api_created; released_before = api_released;
    status = cl_info_create_type111_candidate(&api, factory_only, &profile,
                                               &candidate);
    assert(status == CL_INFO_AUGMENT_ALLOCATION_FAILED && !candidate);
    assert_api_balanced(created_before, released_before);
    fail_dictionary_create = 0;

    for (i = 1; i <= 2; ++i) {
        dictionary_set_calls = 0;
        fail_dictionary_set_at = i;
        created_before = api_created; released_before = api_released;
        status = cl_info_create_type111_candidate(&api, factory_only, &profile,
                                                   &candidate);
        assert(status == CL_INFO_AUGMENT_DICTIONARY_FAILED && !candidate);
        assert_api_balanced(created_before, released_before);
        fail_dictionary_set_at = 0;
    }

    fail_array_create = 1;
    created_before = api_created; released_before = api_released;
    status = cl_info_create_augmented_displays(&api, factory_only, &profile,
                                                &failed_augmented);
    assert(status == CL_INFO_AUGMENT_ALLOCATION_FAILED && !failed_augmented);
    assert_api_balanced(created_before, released_before);
    fail_array_create = 0;

    array_append_calls = 0;
    fail_array_append_at = 1;
    created_before = api_created; released_before = api_released;
    status = cl_info_create_augmented_displays(&api, factory_only, &profile,
                                                &failed_augmented);
    assert(status == CL_INFO_AUGMENT_APPEND_FAILED && !failed_augmented);
    assert_api_balanced(created_before, released_before);
    array_append_calls = 0;
    fail_array_append_at = 2;
    created_before = api_created; released_before = api_released;
    status = cl_info_create_augmented_displays(&api, factory_only, &profile,
                                                &failed_augmented);
    assert(status == CL_INFO_AUGMENT_APPEND_FAILED && !failed_augmented);
    assert_api_balanced(created_before, released_before);
    assert(CFArrayGetCount(factory_only) == 1);
    fail_array_append_at = 0;

    fail_negative_count = 1;
    created_before = api_created; released_before = api_released;
    status = cl_info_create_augmented_displays(&api, factory_only, &profile,
                                                &failed_augmented);
    assert(status == CL_INFO_AUGMENT_INVALID_ARGUMENT && !failed_augmented);
    assert_api_balanced(created_before, released_before);
    status = cl_info_create_type111_candidate(&api, factory_only, &profile,
                                               &candidate);
    assert(status == CL_INFO_AUGMENT_INVALID_ARGUMENT && !candidate);
    fail_negative_count = 0;
    status = cl_info_create_type111_candidate(NULL, factory_only, &profile,
                                               &candidate);
    assert(status == CL_INFO_AUGMENT_INVALID_ARGUMENT && !candidate);
    status = cl_info_create_type111_candidate(&api, NULL, &profile, &candidate);
    assert(status == CL_INFO_AUGMENT_INVALID_ARGUMENT && !candidate);
    status = cl_info_create_type111_candidate(&api, factory_only, NULL,
                                               &candidate);
    assert(status == CL_INFO_AUGMENT_INVALID_ARGUMENT && !candidate);
    status = cl_info_create_type111_candidate(&api, factory_only, &profile, NULL);
    assert(status == CL_INFO_AUGMENT_INVALID_ARGUMENT);

    {
        CFMutableDictionaryRef existing_aux = CFDictionaryCreateMutable(
            kCFAllocatorDefault, 2, &kCFTypeDictionaryKeyCallBacks,
            &kCFTypeDictionaryValueCallBacks);
        CFMutableArrayRef existing_aux_array = CFArrayCreateMutable(
            kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
        CFStringRef other_uuid = CFSTR("12345678-1234-4234-8234-123456789abc");
        CFNumberRef type111 = CFNumberCreate(
            kCFAllocatorDefault, kCFNumberSInt64Type, &(int64_t){111});
        assert(existing_aux && existing_aux_array && type111);
        CFDictionarySetValue(existing_aux, uuid_key, other_uuid);
        CFDictionarySetValue(existing_aux, type_key, type111);
        CFArrayAppendValue(existing_aux_array, existing_aux);
        status = cl_info_create_type111_candidate(
            &api, existing_aux_array, &profile, &candidate);
        assert(status == CL_INFO_AUGMENT_DUPLICATE_AUXILIARY && !candidate);
        CFRelease(existing_aux_array);
        CFRelease(existing_aux);
        CFRelease(type111);
    }
    {
        CFMutableDictionaryRef string_type_aux = CFDictionaryCreateMutable(
            kCFAllocatorDefault, 2, &kCFTypeDictionaryKeyCallBacks,
            &kCFTypeDictionaryValueCallBacks);
        CFMutableArrayRef string_type_array = CFArrayCreateMutable(
            kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
        CFStringRef other_uuid = CFSTR("12345678-1234-4234-8234-123456789abc");
        CFStringRef string_type = CFSTR("111");
        assert(string_type_aux && string_type_array);
        CFDictionarySetValue(string_type_aux, uuid_key, other_uuid);
        CFDictionarySetValue(string_type_aux, type_key, string_type);
        CFArrayAppendValue(string_type_array, string_type_aux);
        status = cl_info_create_type111_candidate(
            &api, string_type_array, &profile, &candidate);
        assert(status == CL_INFO_AUGMENT_DUPLICATE_AUXILIARY && !candidate);
        CFRelease(string_type_array);
        CFRelease(string_type_aux);
    }

    {
        /* Mutable CFData has a measurable retain count on this host. */
        CFMutableDictionaryRef probe = CFDictionaryCreateMutable(
            kCFAllocatorDefault, 1, &kCFTypeDictionaryKeyCallBacks,
            &kCFTypeDictionaryValueCallBacks);
        CFMutableArrayRef array_probe = CFArrayCreateMutable(
            kCFAllocatorDefault, 1, &kCFTypeArrayCallBacks);
        UInt8 byte = 0x5a;
        CFMutableDataRef child = CFDataCreateMutable(kCFAllocatorDefault, 1);
        CFIndex before_dictionary, before_array;
        assert(probe && array_probe && child);
        CFDataAppendBytes(child, &byte, 1);
        before_dictionary = CFGetRetainCount(child);
        api.dictionary_set_value(probe, type_key, child);
        assert(CFGetRetainCount(child) > before_dictionary);
        assert(dictionary_retention_observed);
        before_array = CFGetRetainCount(child);
        assert(api.array_append_value(array_probe, child));
        assert(CFGetRetainCount(child) > before_array);
        assert(array_retention_observed);
        CFRelease(child);
        CFRelease(array_probe);
        CFRelease(probe);
    }

    {
        CFNumberRef malformed = CFNumberCreate(
            kCFAllocatorDefault, kCFNumberSInt64Type, &(int64_t){7});
        CFMutableArrayRef malformed_displays = CFArrayCreateMutable(
            kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
        assert(malformed && malformed_displays);
        CFArrayAppendValue(malformed_displays, malformed);
        status = cl_info_create_type111_candidate(
            &api, malformed_displays, &profile, &candidate);
        assert(status == CL_INFO_AUGMENT_INVALID_ARGUMENT && !candidate);
        CFRelease(malformed_displays);
        CFRelease(malformed);
    }

    {
        CFMutableArrayRef too_many = CFArrayCreateMutable(
            kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
        int i;
        assert(too_many);
        for (i = 0; i < 9; ++i) CFArrayAppendValue(too_many, primary);
        created_before = api_created; released_before = api_released;
        status = cl_info_create_type111_candidate(&api, too_many, &profile,
                                                   &candidate);
        assert(status == CL_INFO_AUGMENT_INVALID_ARGUMENT && !candidate);
        assert_api_balanced(created_before, released_before);
        CFRelease(too_many);
    }

    factory_after = serialize(displays);
    assert(factory_after && CFEqual(factory_before, factory_after));
    assert_primary_unchanged(primary, primary_identifier);
    CFRelease(roundtrip);
    CFRelease(factory_after);
    CFRelease(augmented_data);
    CFRelease(factory_before);
    api.release(augmented);
    assert_api_balanced(api_start_created, api_start_released);
    assert(insertion_retains_children && dictionary_retention_observed &&
           array_retention_observed);
    printf("NATIVE_INFO_AUGMENT_HOST_CF_PASS primary_preserved=PASS capability_gate=PASS server_info_replacement=PASS binary_plist=PASS duplicate_casefold=PASS ownership_ledger=PASS failure_rollback=PASS target_runtime=NOT_RUN\n");
    CFRelease(width);
    CFRelease(height);
    CFRelease(secondary_type);
    CFRelease(primary_identifier);
    CFRelease(factory_only);
    CFRelease(failed_server_info);
    CFRelease(failed_displays);
    CFRelease(server_info);
    CFRelease(receiver_displays);
    CFRelease(displays);
    CFRelease(primary);
    CFRelease(owner_secondary);
    return 0;
}
