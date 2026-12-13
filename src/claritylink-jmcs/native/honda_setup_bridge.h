#ifndef CLARITYLINK_HONDA_SETUP_BRIDGE_H
#define CLARITYLINK_HONDA_SETUP_BRIDGE_H

#include "setup_dispatch.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Synthetic normalized callback shape used by this offline harness. It is not
 * a recovered or verified receiver ABI, and must not be bound to an executable
 * address. Any future integration needs independently authorized interface
 * evidence and a separate reviewed adapter. */
#if defined(CL_SYNTHETIC_ARM32_ABI)
_Static_assert(sizeof(void *) == 4, "synthetic bridge check requires 32-bit pointers");
#endif
typedef int32_t (*CLModelOriginalSetupFn)(
    void *opaque_session, const void *opaque_request,
    void **response_dictionary_out);

typedef enum CLHondaExtractStatus {
    CL_HONDA_EXTRACT_NONE = 0,
    CL_HONDA_EXTRACT_ONE_TYPE111 = 1,
    CL_HONDA_EXTRACT_INVALID = 2,
    CL_HONDA_EXTRACT_AUTHORITY_UNAVAILABLE = 3,
    CL_HONDA_EXTRACT_BINDING_UNAVAILABLE = 4
} CLHondaExtractStatus;

/* ONE_TYPE111 must borrow the exact receiver_session passed to stock SETUP
 * as out_request->parent_session. Normalize any supplier-specific handles
 * before entering this bridge. Identity alone grants no authority. The
 * validator must still check the live generation, negotiated capability
 * and child association against the receiver's own session state. */
typedef CLHondaExtractStatus (*CLHondaExtractType111Fn)(
    void *context, void *receiver_session, const void *request_dictionary,
    CLNativeSetupRequest *out_request, size_t *out_type111_count);

/* Must return a separately owned response candidate, preserving every stock
 * response field/entry and appending exactly one independently owned child
 * entry. It may not mutate stock_response. */
typedef int32_t (*CLHondaBuildResponseCandidateFn)(
    void *context, const void *stock_response,
    const void *type111_response_entry, void **out_candidate_response);
typedef void (*CLHondaReleaseResponseFn)(void *context, void *response);

typedef enum CLHondaBridgeCode {
    CL_HONDA_BRIDGE_STOCK_ONLY = 0,
    CL_HONDA_BRIDGE_TYPE111_PENDING = 1,
    CL_HONDA_BRIDGE_TYPE111_COMMITTED = 2,
    CL_HONDA_BRIDGE_STOCK_ERROR = 3,
    CL_HONDA_BRIDGE_BINDING_UNAVAILABLE = 4,
    CL_HONDA_BRIDGE_EXTRACT_FAILED = 5,
    CL_HONDA_BRIDGE_CHILD_REJECTED = 6,
    CL_HONDA_BRIDGE_RESPONSE_BUILD_FAILED = 7,
    CL_HONDA_BRIDGE_SERIALIZATION_FAILED = 8,
    CL_HONDA_BRIDGE_COMMIT_FAILED = 9,
    CL_HONDA_BRIDGE_INVALID_ARGUMENT = 10,
    CL_HONDA_BRIDGE_PENDING_DELIVERY = 11,
    CL_HONDA_BRIDGE_DELIVERY_FAILED = 12,
    CL_HONDA_BRIDGE_PARENT_ENDED = 13,
    CL_HONDA_BRIDGE_CLEANUP_FAILED = 14,
    CL_HONDA_BRIDGE_ACTIVATION_FAILED = 15
} CLHondaBridgeCode;

typedef enum CLHondaDeliveryOutcome {
    CL_HONDA_DELIVERY_SENT = 0,
    CL_HONDA_DELIVERY_NOT_PUBLISHED = 1,
    CL_HONDA_DELIVERY_PARTIAL_OR_UNKNOWN = 2
} CLHondaDeliveryOutcome;

typedef enum CLHondaSocketWriteStatus {
    CL_HONDA_SOCKET_WRITE_COMPLETE = 0,
    CL_HONDA_SOCKET_WRITE_RETRY = 11
} CLHondaSocketWriteStatus;

typedef struct CLHondaSetupBridgeBindings {
    void *context;
    CLModelOriginalSetupFn original_setup;
    CLHondaExtractType111Fn extract_type111;
    CLHondaBuildResponseCandidateFn build_response_candidate;
    CLHondaReleaseResponseFn release_response;
    CLNativeSetupOps type111_ops;
} CLHondaSetupBridgeBindings;

typedef struct CLHondaSetupBridgeResult {
    CLHondaBridgeCode code;
    int32_t stock_status;
    void *stock_response;
    void *candidate_response;
    void *selected_response;
    CLNativeSetupResult child;
    /* Main context belongs to extract/build/release callbacks. Type111 context
     * is captured separately from type111_ops.context and used for every
     * prepare/commit/rollback/withdraw operation. Both must outlive cleanup. */
    void *callback_context;
    void *type111_callback_context;
    CLHondaReleaseResponseFn captured_release_response;
    int32_t (*captured_withdraw_type111)(void *context,
                                         uint64_t parent_generation,
                                         uint64_t stream_generation);
    int32_t (*captured_withdraw_parent_type111)(
        void *context, uint64_t parent_generation);
    int32_t (*captured_enable_type111)(void *context,
                                      uint64_t parent_generation,
                                      uint64_t stream_generation);
    uint64_t parent_generation;
    uint64_t stream_generation;
    int32_t pending;
    /* Set only while the bridge has retained stock for a candidate delivery
     * transaction. Stock-only/fallback results remain caller-owned. */
    int32_t stock_response_retained;
    int32_t awaiting_delivery;
    /* Covers synchronous activation callbacks that may reenter parent teardown. */
    int32_t delivery_in_progress;
    /* Defers teardown while a synchronous transaction/withdraw callback owns
     * the child state. Parent termination remains terminal during the defer. */
    int32_t callback_in_progress;
    int32_t parent_end_cleanup_complete;
    int32_t delivery_confirmed;
    int32_t parent_ended;
    int32_t withdrawal_attempted;
    int32_t withdrawal_status;
    int32_t resources_may_remain;
} CLHondaSetupBridgeResult;

/* Calls the original whole-request SETUP exactly once. Disabled, non-SETUP
 * and stock-error paths preserve its status and response pointer. When
 * enabled, missing Honda bindings are explicit and the stock response stays
 * selected. The caller owns selected_response unless the bridge explicitly
 * retains it through the delivery transaction. */
CLHondaBridgeCode cl_honda_setup_bridge_call(
    const CLHondaSetupBridgeBindings *bindings, int32_t extension_enabled,
    void *receiver_session, const void *request_dictionary,
    CLHondaSetupBridgeResult *out_result);

/* Call after candidate serialization into a private, untransmitted buffer.
 * Callback context and cleanup functions were captured during preparation.
 * A committed child remains pending until a delivery outcome is reported. */
CLHondaBridgeCode cl_honda_setup_bridge_complete(
    CLHondaSetupBridgeResult *result, int32_t serialization_succeeded);

/* SENT means the full response passed the transport's completed-write edge.
 * NOT_PUBLISHED transfers untouched stock response ownership for fallback.
 * PARTIAL_OR_UNKNOWN withdraws the child and releases both response graphs. */
CLHondaBridgeCode cl_honda_setup_bridge_delivery(
    CLHondaSetupBridgeResult *result, CLHondaDeliveryOutcome outcome);

/* Normalizes the hash-matched JMCS SocketWriteData result described in
 * research/carplay/honda-http-failure-session-cleanup.md: zero means all
 * iovecs were consumed by the local socket; it does not prove peer receipt.
 * 11 means partial progress or EAGAIN and the receiver will retry. Other
 * terminal errors are partial/unknown because earlier writes may already
 * have sent a prefix. This helper is not wired to a Honda callback; the
 * recovered receiver exposes no supported completion observer. */
CLHondaBridgeCode cl_honda_setup_bridge_socket_write_status(
    CLHondaSetupBridgeResult *result, int32_t socket_write_status);

/* Serialize with the transaction on its owner queue. Only signal closure of
 * this exact parent, never a child stop or a generic device disconnect.
 * After successful preparation, close rolls back any pending child and
 * revokes the parent generation even if the child already failed. Captured
 * contexts must remain live through cleanup. Repeated calls are idempotent
 * and the owner must tolerate revocation after rollback or withdrawal. */
CLHondaBridgeCode cl_honda_setup_bridge_parent_ended(
    CLHondaSetupBridgeResult *result);

#ifdef __cplusplus
}
#endif

#endif
