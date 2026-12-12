#include <CoreFoundation/CoreFoundation.h>
#include <assert.h>
#include <stdio.h>

#include "../../../src/claritylink-jmcs/native/receiver_display_state.h"

static int invalidate_factory;
static int incomplete_descriptor;
static CLCFTypeRef factory_value;
static CLReceiverDisplayState *test_state;
static CLCFAPI *test_api;
static CLInfoSessionView *test_owner;
static CLCFTypeRef test_primary_displays;
static CLCFTypeRef test_primary_descriptor;
static const CLDisplayProfile *test_profile;
static uint64_t test_generation;
static int attempt_nested_begin;
static CLReceiverDisplayResult nested_begin_result;
static int attempt_nested_registration;
static CLReceiverDisplayResult nested_registration_result;
static int rebegin_during_release;

static CLInfoAugmentResult create_descriptor(
    const CLInfoSessionView *, uint64_t, CLCFTypeRef, CLCFTypeRef *);
static CLInfoAugmentResult validate_descriptor(
    const CLInfoSessionView *, uint64_t, CLCFTypeRef, CLCFTypeRef);

static int is_array(CLCFTypeRef value) {
    if (test_state && test_api && attempt_nested_begin) {
        attempt_nested_begin = 0;
        nested_begin_result = cl_receiver_display_begin_session(test_state,
            test_api, test_generation, test_primary_displays,
            test_primary_descriptor, test_profile);
    }
    return CFGetTypeID(value) == CFArrayGetTypeID();
}
static int is_dictionary(CLCFTypeRef value) {
    return CFGetTypeID(value) == CFDictionaryGetTypeID();
}
static CLCFIndex array_count(CLCFTypeRef value) {
    return CFArrayGetCount((CFArrayRef)value);
}
static CLCFTypeRef array_at(CLCFTypeRef value, CLCFIndex index) {
    return CFArrayGetValueAtIndex((CFArrayRef)value, index);
}
static void release_value(CLCFTypeRef value) {
    if (rebegin_during_release && value == factory_value) {
        rebegin_during_release = 0;
        assert(cl_receiver_display_begin_session(test_state, test_api,
            test_generation + 1, test_primary_displays, test_primary_descriptor,
            test_profile) == CL_RECEIVER_DISPLAY_OK);
    }
    CFRelease(value);
}

static CLInfoAugmentResult create_descriptor(
    const CLInfoSessionView *owner, uint64_t generation,
    CLCFTypeRef primary_displays, CLCFTypeRef *out_descriptor) {
    (void)primary_displays;
    if (attempt_nested_registration) {
        attempt_nested_registration = 0;
        nested_registration_result = cl_receiver_display_register_secondary(
            test_state, test_api, test_owner, generation,
            create_descriptor, validate_descriptor);
    }
    *out_descriptor = CFRetain(factory_value);
    if (invalidate_factory) ((CLInfoSessionView *)owner)->generation = generation + 1;
    return CL_INFO_AUGMENT_OK;
}

static CLInfoAugmentResult validate_descriptor(
    const CLInfoSessionView *owner, uint64_t generation,
    CLCFTypeRef primary_displays, CLCFTypeRef descriptor) {
    int64_t type = 0, width = 0, height = 0;
    CFNumberRef type_number, width_number, height_number;
    (void)primary_displays;
    if (owner->generation != generation || !test_state ||
        !(test_state->accepted_capabilities & CL_RECEIVER_CAP_ALT_SCREEN))
        return CL_INFO_AUGMENT_CAPABILITY_NOT_ACCEPTED;
    if (!descriptor) return CL_INFO_AUGMENT_OK;
    if (incomplete_descriptor) return CL_INFO_AUGMENT_INVALID_ARGUMENT;
    type_number = CFDictionaryGetValue(descriptor, CFSTR("type"));
    width_number = CFDictionaryGetValue(descriptor, CFSTR("widthPixels"));
    height_number = CFDictionaryGetValue(descriptor, CFSTR("heightPixels"));
    if (!type_number || !width_number || !height_number ||
        !CFNumberGetValue(type_number, kCFNumberSInt64Type, &type) || type != 111 ||
        !CFNumberGetValue(width_number, kCFNumberSInt64Type, &width) || width != 800 ||
        !CFNumberGetValue(height_number, kCFNumberSInt64Type, &height) || height != 480)
        return CL_INFO_AUGMENT_INVALID_ARGUMENT;
    return CL_INFO_AUGMENT_OK;
}

int main(void) {
    CLCFAPI api = {0};
    CLReceiverDisplayState state = {0};
    CLReceiverDisplayOwnerContext context = {0};
    CLInfoSessionView owner;
    CFMutableArrayRef primary_displays = CFArrayCreateMutable(
        kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
    CFMutableDictionaryRef primary = CFDictionaryCreateMutable(
        kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks,
        &kCFTypeDictionaryValueCallBacks);
    CFMutableDictionaryRef primary2 = CFDictionaryCreateMutable(
        kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks,
        &kCFTypeDictionaryValueCallBacks);
    CFMutableDictionaryRef secondary = CFDictionaryCreateMutable(
        kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks,
        &kCFTypeDictionaryValueCallBacks);
    CFNumberRef type = CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt64Type,
                                       &(int64_t){111});
    CFNumberRef width = CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt64Type,
                                        &(int64_t){800});
    CFNumberRef height = CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt64Type,
                                         &(int64_t){480});
    const uint64_t generation = 1;
    assert(primary_displays && primary && primary2 && secondary && type && width && height);
    CFDictionarySetValue(secondary, CFSTR("type"), type);
    CFDictionarySetValue(secondary, CFSTR("widthPixels"), width);
    CFDictionarySetValue(secondary, CFSTR("heightPixels"), height);
    CFArrayAppendValue(primary_displays, primary);
    CFArrayAppendValue(primary_displays, primary2);
    factory_value = secondary;
    api.is_array = is_array;
    api.is_dictionary = is_dictionary;
    api.array_get_count = array_count;
    api.array_get_value_at_index = array_at;
    api.release = release_value;
    test_api = &api;
    test_primary_displays = primary_displays;
    test_primary_descriptor = primary;
    test_profile = &context.profile;
    test_generation = generation;
    context.profile.augmentation_policy = CL_INFO_AUGMENT_POLICY_OWNER_DESCRIPTOR_FACTORY;
    context.state = &state;
    test_state = &state;

    assert(cl_receiver_display_state_init(&state) == CL_RECEIVER_DISPLAY_OK);
    attempt_nested_begin = 1;
    assert(cl_receiver_display_begin_session(&state, &api, generation,
        primary_displays, primary, &context.profile) == CL_RECEIVER_DISPLAY_OK);
    assert(nested_begin_result == CL_RECEIVER_DISPLAY_INVALID_STATE);
    owner = (CLInfoSessionView){generation, primary_displays, &context.profile};
    test_owner = &owner;
    assert(cl_receiver_display_set_geometry(&state, generation,
        &(CLReceiverDisplayGeometry){100, 60, 800, 480, 0, 0, 800, 480}) ==
        CL_RECEIVER_DISPLAY_OK);
    assert(cl_receiver_display_set_capabilities(&state, generation,
        CL_RECEIVER_CAP_ALT_SCREEN, CL_RECEIVER_CAP_ALT_SCREEN) == CL_RECEIVER_DISPLAY_OK);
    attempt_nested_registration = 1;
    assert(cl_receiver_display_register_secondary(&state, &api, &owner, generation,
        create_descriptor, validate_descriptor) == CL_RECEIVER_DISPLAY_OK);
    assert(nested_registration_result == CL_RECEIVER_DISPLAY_INVALID_STATE);
    assert(state.lifecycle == CL_RECEIVER_DISPLAY_SECONDARY_REGISTERED &&
           state.primary_descriptor == primary && state.secondary_descriptor == secondary &&
           state.primary_role == CL_RECEIVER_DISPLAY_ROLE_FACTORY_PRIMARY &&
           state.secondary_role == CL_RECEIVER_DISPLAY_ROLE_INDEPENDENT_NAVIGATION &&
           state.secondary_geometry.presentation_width_px == 800);
    assert(cl_receiver_display_register_secondary(&state, &api, &owner, generation,
        create_descriptor, validate_descriptor) == CL_RECEIVER_DISPLAY_DUPLICATE);
    assert(cl_receiver_display_withdraw_secondary(&state, &api, generation) ==
        CL_RECEIVER_DISPLAY_OK);
    assert(state.lifecycle == CL_RECEIVER_DISPLAY_CAPABILITIES_READY &&
           state.primary_descriptor == primary && !state.secondary_descriptor &&
           state.primary_role == CL_RECEIVER_DISPLAY_ROLE_FACTORY_PRIMARY &&
           state.secondary_role == CL_RECEIVER_DISPLAY_ROLE_UNSPECIFIED);

    incomplete_descriptor = 1;
    assert(cl_receiver_display_register_secondary(&state, &api, &owner, generation,
        create_descriptor, validate_descriptor) == CL_RECEIVER_DISPLAY_INVALID_ARGUMENT);
    assert(state.lifecycle == CL_RECEIVER_DISPLAY_CAPABILITIES_READY &&
           !state.secondary_descriptor);
    incomplete_descriptor = 0;
    invalidate_factory = 1;
    assert(cl_receiver_display_register_secondary(&state, &api, &owner, generation,
        create_descriptor, validate_descriptor) == CL_RECEIVER_DISPLAY_STALE_GENERATION);
    assert(!state.secondary_descriptor &&
           state.lifecycle == CL_RECEIVER_DISPLAY_CAPABILITIES_READY);
    invalidate_factory = 0;
    owner.generation = generation;
    assert(cl_receiver_display_end_session(&state, &api, generation) ==
        CL_RECEIVER_DISPLAY_OK);
    assert(cl_receiver_display_state_init(&state) == CL_RECEIVER_DISPLAY_OK);
    assert(cl_receiver_display_begin_session(&state, &api, generation,
        primary_displays, primary, &context.profile) == CL_RECEIVER_DISPLAY_STALE_GENERATION);
    assert(cl_receiver_display_begin_session(&state, &api, generation + 1,
        primary_displays, primary, &context.profile) == CL_RECEIVER_DISPLAY_OK);
    test_generation = generation + 1;
    owner.generation = test_generation;
    assert(cl_receiver_display_set_geometry(&state, test_generation,
        &(CLReceiverDisplayGeometry){100, 60, 800, 480, 0, 0, 800, 480}) ==
        CL_RECEIVER_DISPLAY_OK);
    assert(cl_receiver_display_set_capabilities(&state, test_generation,
        CL_RECEIVER_CAP_ALT_SCREEN, CL_RECEIVER_CAP_ALT_SCREEN) == CL_RECEIVER_DISPLAY_OK);
    assert(cl_receiver_display_register_secondary(&state, &api, &owner,
        test_generation, create_descriptor, validate_descriptor) == CL_RECEIVER_DISPLAY_OK);
    rebegin_during_release = 1;
    assert(cl_receiver_display_end_session(&state, &api, test_generation) ==
        CL_RECEIVER_DISPLAY_OK);
    assert(state.receiver_initialized && state.generation == test_generation + 1 &&
           state.primary_displays == primary_displays && !state.secondary_descriptor);
    assert(cl_receiver_display_end_session(&state, &api, test_generation + 1) ==
        CL_RECEIVER_DISPLAY_OK);
    CFRelease(height);
    CFRelease(width);
    CFRelease(type);
    CFRelease(secondary);
    CFRelease(primary2);
    CFRelease(primary);
    CFRelease(primary_displays);
    puts("RECEIVER_DISPLAY_STATE_PASS");
    return 0;
}
