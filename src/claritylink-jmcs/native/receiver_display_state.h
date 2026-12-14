#ifndef CLARITYLINK_RECEIVER_DISPLAY_STATE_H
#define CLARITYLINK_RECEIVER_DISPLAY_STATE_H

#include "info_augmentation.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Receiver-owned lifecycle and geometry model. Values describe the owner’s
 * inputs; this module assigns no Honda wire keys or protocol values. */
typedef enum CLReceiverDisplayLifecycle {
    CL_RECEIVER_DISPLAY_UNINITIALIZED = 0,
    CL_RECEIVER_DISPLAY_PRIMARY_ONLY = 1,
    CL_RECEIVER_DISPLAY_CAPABILITIES_READY = 2,
    CL_RECEIVER_DISPLAY_SECONDARY_REGISTERED = 3,
    CL_RECEIVER_DISPLAY_TERMINATED = 4,
    CL_RECEIVER_DISPLAY_WITHDRAWING = 5
} CLReceiverDisplayLifecycle;

typedef enum CLReceiverDisplayRole {
    CL_RECEIVER_DISPLAY_ROLE_UNSPECIFIED = 0,
    CL_RECEIVER_DISPLAY_ROLE_FACTORY_PRIMARY = 1,
    CL_RECEIVER_DISPLAY_ROLE_INDEPENDENT_NAVIGATION = 2
} CLReceiverDisplayRole;

typedef enum CLReceiverDisplayCapability {
    CL_RECEIVER_CAP_ALT_SCREEN = 1u << 0
} CLReceiverDisplayCapability;

typedef struct CLReceiverDisplayState {
    uint64_t generation;
    CLCFTypeRef primary_displays; /* borrowed from the session owner */
    CLCFTypeRef primary_descriptor; /* borrowed; never copied or modified */
    CLCFTypeRef secondary_descriptor; /* owned after successful registration */
    const CLDisplayProfile *profile;
    CLReceiverDisplayGeometry secondary_geometry;
    CLReceiverDisplayRole primary_role;
    CLReceiverDisplayRole secondary_role;
    uint32_t supported_capabilities;
    uint32_t accepted_capabilities;
    CLReceiverDisplayLifecycle lifecycle;
    unsigned primary_owned_by_factory : 1;
    unsigned receiver_initialized : 1;
    unsigned capabilities_initialized : 1;
    unsigned geometry_initialized : 1;
    unsigned begin_in_progress : 1;
    unsigned registration_in_progress : 1;
    unsigned advertisement_in_progress : 1;
    unsigned lab_max_fps : 7; /* zero until explicitly configured */
    uint64_t registration_generation;
    uint64_t advertisement_generation;
    CLCFTypeRef deferred_release_descriptor;
} CLReceiverDisplayState;

/* The profile is embedded first so existing owner policy/profile fields remain
 * unchanged. New callers pass this context explicitly; do not recover it from
 * an arbitrary profile pointer. */
typedef struct CLReceiverDisplayOwnerContext {
    CLDisplayProfile profile;
    CLReceiverDisplayState *state;
} CLReceiverDisplayOwnerContext;

typedef enum CLReceiverDisplayResult {
    CL_RECEIVER_DISPLAY_OK = 0,
    CL_RECEIVER_DISPLAY_INVALID_ARGUMENT = 1,
    CL_RECEIVER_DISPLAY_STALE_GENERATION = 2,
    CL_RECEIVER_DISPLAY_UNSUPPORTED = 3,
    CL_RECEIVER_DISPLAY_NOT_ACCEPTED = 4,
    CL_RECEIVER_DISPLAY_INVALID_GEOMETRY = 5,
    CL_RECEIVER_DISPLAY_DUPLICATE = 6,
    CL_RECEIVER_DISPLAY_INVALID_STATE = 7
} CLReceiverDisplayResult;

/* Project fixtures only. Borrow immutable inputs for this call. The trusted
 * fixture adapter returns a +1 deeply immutable plist copy or NULL. The
 * caller releases a successful output with api->release. Use a separate
 * output slot. No owner, session, registration or publication is involved. */
typedef CLCFTypeRef (*CLLabImmutableCopy)(CLCFTypeRef descriptor);
CLReceiverDisplayResult cl_lab_copy_validated_descriptor(
    const CLCFAPI *api, CLCFTypeRef primary_displays,
    const CLDisplayProfile *profile, const CLReceiverDisplayGeometry *geometry,
    int32_t fps, CLLabImmutableCopy copy_immutable, CLCFTypeRef *out_descriptor);

/* Internal serialized borrow. Callers reject nested operations before entry.
 * Withdrawal detaches immediately. Release only after the last callback. */
static inline void cl_display_begin_borrow(CLReceiverDisplayState *state,
                                           uint64_t generation) {
    state->advertisement_in_progress = 1;
    state->advertisement_generation = generation;
}

static inline void cl_display_finish_borrow(CLReceiverDisplayState *state,
                                            const CLCFAPI *api) {
    if (state->deferred_release_descriptor) {
        CLCFTypeRef deferred = state->deferred_release_descriptor;
        state->deferred_release_descriptor = 0;
        api->release(deferred);
    }
    state->advertisement_in_progress = 0;
    state->advertisement_generation = 0;
}

/* State storage must be zero-initialized before first use. Initialization is
 * rejected while a session is active and is safe to repeat after termination. */
CLReceiverDisplayResult cl_receiver_display_state_init(
    CLReceiverDisplayState *state);
CLReceiverDisplayResult cl_receiver_display_begin_session(
    CLReceiverDisplayState *state, const CLCFAPI *api, uint64_t generation,
    CLCFTypeRef primary_displays, CLCFTypeRef primary_descriptor,
    const CLDisplayProfile *profile);
CLReceiverDisplayResult cl_receiver_display_set_capabilities(
    CLReceiverDisplayState *state, uint64_t generation,
    uint32_t supported, uint32_t accepted);
CLReceiverDisplayResult cl_receiver_display_set_lab_max_fps(
    CLReceiverDisplayState *state, uint64_t generation, int32_t fps);
CLReceiverDisplayResult cl_receiver_display_set_geometry(
    CLReceiverDisplayState *state, uint64_t generation,
    const CLReceiverDisplayGeometry *geometry);
CLReceiverDisplayResult cl_receiver_display_register_secondary(
    CLReceiverDisplayState *state, const CLCFAPI *api,
    const CLInfoSessionView *owner, uint64_t generation,
    CLInfoOwnedDescriptorFactory create_owner_descriptor,
    CLInfoOwnedDescriptorValidator validate_owner_descriptor);
CLReceiverDisplayResult cl_receiver_display_withdraw_secondary(
    CLReceiverDisplayState *state, const CLCFAPI *api, uint64_t generation);
CLReceiverDisplayResult cl_receiver_display_end_session(
    CLReceiverDisplayState *state, const CLCFAPI *api, uint64_t generation);

#ifdef __cplusplus
}
#endif
#endif
