#ifndef CLARITYLINK_HONDA_SETUP_TRANSPORT_H
#define CLARITYLINK_HONDA_SETUP_TRANSPORT_H

#include <stdint.h>
#include "setup_dispatch.h"

#ifdef __cplusplus
extern "C" {
#endif

#define CL_HONDA_SETUP_TRANSPORT_MAX_ACCEPT_TIMEOUT_MS 5000U

typedef enum CLHondaSetupTransportResult {
    CL_HONDA_SETUP_TRANSPORT_OK = 0,
    CL_HONDA_SETUP_TRANSPORT_INVALID_ARGUMENT = -1,
    CL_HONDA_SETUP_TRANSPORT_INVALID_STATE = -2,
    CL_HONDA_SETUP_TRANSPORT_STALE_GENERATION = -3,
    CL_HONDA_SETUP_TRANSPORT_INVALID_ADDRESS = -4,
    CL_HONDA_SETUP_TRANSPORT_SOCKET_FAILED = -5,
    CL_HONDA_SETUP_TRANSPORT_TIMEOUT = -6,
    CL_HONDA_SETUP_TRANSPORT_ACCEPT_FAILED = -7,
    CL_HONDA_SETUP_TRANSPORT_INTERRUPTED = -8,
    CL_HONDA_SETUP_TRANSPORT_PEER_REJECTED = -9,
    CL_HONDA_SETUP_TRANSPORT_AUTHORITY_UNAVAILABLE = -10,
    CL_HONDA_SETUP_TRANSPORT_CLOSE_FAILED = -11,
    CL_HONDA_SETUP_TRANSPORT_CLOCK_FAILED = -12
} CLHondaSetupTransportResult;

typedef enum CLHondaSetupTransportState {
    CL_HONDA_SETUP_TRANSPORT_EMPTY = 0,
    CL_HONDA_SETUP_TRANSPORT_PREPARED = 1,
    CL_HONDA_SETUP_TRANSPORT_COMMITTED = 2
} CLHondaSetupTransportState;

/* Project-owned per-stream socket resources. Initialize once before use and
 * do not copy while any file descriptor is live. All transitions must be
 * serialized by the caller. This is not a Honda object or Honda ABI. */
typedef struct CLHondaSetupTransport {
    uint32_t magic;
    uint32_t state;
    int32_t listener_fd;
    int32_t accepted_fd;
    uint16_t data_port;
    uint16_t reserved;
    uint64_t parent_generation;
    uint64_t stream_generation;
} CLHondaSetupTransport;

#define CL_HONDA_SETUP_TRANSPORT_IPV4_TEXT_MAX 16U

/* Project-owned value passed to a candidate-response builder. It is not a
 * CFLite object, Honda structure, or wire descriptor. */
typedef struct CLHondaSetupTransportCandidate {
    uint32_t magic;
    uint16_t data_port;
    uint16_t reserved;
    uint64_t parent_generation;
    uint64_t stream_generation;
    /* Opaque candidate owned by the delegated media provider. It is carried
     * with this adapter token so one response builder can coordinate both
     * candidates without assigning either a Honda wire representation. */
    const void *media_candidate_entry;
} CLHondaSetupTransportCandidate;

/* The owner must consult an already established, stream-specific authority
 * boundary. This callback receives no Honda private data and must return
 * promptly. It must not recursively accept on this transport; parent
 * revocation may synchronously withdraw it, and accept revalidates the
 * transport before retaining the accepted descriptor. Return 1 to authorize,
 * 0 to reject, and any other value to fail closed. Address-only checks are
 * not authentication unless the owning contract establishes them as
 * sufficient. */
typedef int32_t (*CLHondaSetupTransportAuthorizePeerFn)(
    void *context, int32_t accepted_fd, uint64_t parent_generation,
    uint64_t stream_generation);

/* Runs only after the peer authorizer accepts and the transport owns the
 * accepted descriptor. It must enable media for the exact same generations.
 * A failed callback causes the adapter to withdraw both media and transport. */
typedef int32_t (*CLHondaSetupTransportPeerAdmittedFn)(
    void *context, uint64_t parent_generation, uint64_t stream_generation);

/* One adapter context owns one Type111 child. Call initialization once before
 * use; do not reinitialize while descriptors are live. The caller supplies
 * the existing project-owned factory, authority, and provider lifecycle
 * callbacks as one transaction owner. Initialization requires both a peer
 * authorizer and a post-authorization media admission callback; tests may use
 * modeled inputs, but production use requires an evidenced stream-specific
 * security owner. */
typedef struct CLHondaSetupTransportSetupAdapter {
    uint32_t magic;
    CLHondaSetupTransport transport;
    char bind_ipv4[CL_HONDA_SETUP_TRANSPORT_IPV4_TEXT_MAX];
    CLNativeSetupOps transaction_owner;
    CLHondaSetupTransportAuthorizePeerFn authorize_peer;
    void *authorization_context;
    CLHondaSetupTransportPeerAdmittedFn peer_admitted;
    void *peer_admission_context;
    CLHondaSetupTransportCandidate candidate;
    void *media_transaction;
    const void *media_candidate_entry;
    int32_t transaction_pending;
    int32_t media_prepared;
    int32_t media_committed;
    int32_t media_withdrawn;
    int32_t media_parent_withdrawn;
    int32_t response_serialized;
    int32_t response_delivered;
    int32_t peer_admission_complete;
    int32_t parent_revoked;
    uint64_t revoked_parent_generation;
    uint64_t last_parent_generation;
    uint64_t retired_parent_generation;
    uint64_t retired_stream_generation;
    int32_t cleanup_failed;
} CLHondaSetupTransportSetupAdapter;

/* Call from a project-owned CLNativeSetupOps prepare callback only after the
 * existing readiness/authority validation succeeds. bind_ipv4 must be an
 * explicit numeric IPv4 address; there is no wildcard or interface default.
 * Port zero asks the OS for an ephemeral independent listener. */
void cl_honda_setup_transport_init(CLHondaSetupTransport *transport);
CLHondaSetupTransportResult cl_honda_setup_transport_prepare(
    CLHondaSetupTransport *transport, uint64_t parent_generation,
    uint64_t stream_generation, const char *bind_ipv4);
uint16_t cl_honda_setup_transport_data_port(
    const CLHondaSetupTransport *transport);

/* Keep the listener prepared until the existing response-delivery boundary
 * confirms the candidate SETUP response. accept is unavailable before commit
 * and owns at most one accepted socket. The returned fd is borrowed; the
 * transport closes it during generation withdrawal. */
CLHondaSetupTransportResult cl_honda_setup_transport_commit(
    CLHondaSetupTransport *transport, uint64_t parent_generation,
    uint64_t stream_generation);
CLHondaSetupTransportResult cl_honda_setup_transport_accept(
    CLHondaSetupTransport *transport, uint64_t parent_generation,
    uint64_t stream_generation, uint32_t timeout_ms,
    CLHondaSetupTransportAuthorizePeerFn authorize_peer,
    void *authorization_context);
/* A failed or stale borrow returns -1. The owner must assign a fresh
 * parent/stream generation pair for each lifetime and hold serialization
 * through the last use of the descriptor. Never cache across withdrawal.
 * OS descriptor numbers may be reused. */
int32_t cl_honda_setup_transport_borrow_fd(
    const CLHondaSetupTransport *transport, uint64_t parent_generation,
    uint64_t stream_generation);

CLHondaSetupTransportResult cl_honda_setup_transport_rollback(
    CLHondaSetupTransport *transport, uint64_t parent_generation,
    uint64_t stream_generation);
CLHondaSetupTransportResult cl_honda_setup_transport_withdraw_stream(
    CLHondaSetupTransport *transport, uint64_t parent_generation,
    uint64_t stream_generation);
CLHondaSetupTransportResult cl_honda_setup_transport_withdraw_parent(
    CLHondaSetupTransport *transport, uint64_t parent_generation);

/* Populate callbacks for the existing CLNativeSetupOps transaction. The
 * factory, validation, and media lifecycle callbacks remain delegated to the
 * original owner. prepare stages both provider media and an internal port
 * token; commit records successful private serialization without enabling
 * acceptance; enable runs only after confirmed response delivery. The media
 * remains closed until setup_accept completes both peer authorization and
 * peer_admitted for the same generation. The response candidate is an opaque
 * composite for the caller's builder; this adapter invents no CFLite keys or
 * wire fields. */
CLHondaSetupTransportResult cl_honda_setup_transport_setup_adapter_init(
    CLHondaSetupTransportSetupAdapter *adapter,
    const CLNativeSetupOps *transaction_owner, const char *bind_ipv4,
    CLHondaSetupTransportAuthorizePeerFn authorize_peer,
    void *authorization_context,
    CLHondaSetupTransportPeerAdmittedFn peer_admitted,
    void *peer_admission_context, CLNativeSetupOps *out_ops);
CLHondaSetupTransportResult cl_honda_setup_transport_candidate_data_port(
    const void *candidate_entry, uint64_t parent_generation,
    uint64_t stream_generation, uint16_t *out_port);
CLHondaSetupTransportResult cl_honda_setup_transport_candidate_media_entry(
    const void *candidate_entry, uint64_t parent_generation,
    uint64_t stream_generation, const void **out_media_entry);
CLHondaSetupTransportResult cl_honda_setup_transport_setup_accept(
    CLHondaSetupTransportSetupAdapter *adapter, uint64_t parent_generation,
    uint64_t stream_generation, uint32_t timeout_ms);

#ifdef __cplusplus
}
#endif

#endif
