#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include "honda_setup_transport.h"

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <poll.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#define CL_HONDA_SETUP_TRANSPORT_MAGIC 0x43535431U
#define CL_HONDA_SETUP_TRANSPORT_SETUP_MAGIC 0x43535441U
#define CL_HONDA_SETUP_TRANSPORT_CANDIDATE_MAGIC 0x43535443U

static int transport_valid(const CLHondaSetupTransport *transport) {
    return transport && transport->magic == CL_HONDA_SETUP_TRANSPORT_MAGIC &&
           transport->state <= CL_HONDA_SETUP_TRANSPORT_COMMITTED;
}

static int set_close_on_exec(int fd) {
    int flags = fcntl(fd, F_GETFD, 0);
    return flags >= 0 && fcntl(fd, F_SETFD, flags | FD_CLOEXEC) == 0;
}

static int set_nonblocking(int fd) {
    int flags = fcntl(fd, F_GETFL, 0);
    return flags >= 0 && fcntl(fd, F_SETFL, flags | O_NONBLOCK) == 0;
}

static CLHondaSetupTransportResult close_owned_resources(
    CLHondaSetupTransport *transport) {
    int accepted_fd = transport->accepted_fd;
    int listener_fd = transport->listener_fd;
    int failed = 0;
    transport->accepted_fd = -1;
    transport->listener_fd = -1;
    transport->state = CL_HONDA_SETUP_TRANSPORT_EMPTY;
    transport->data_port = 0;
    transport->parent_generation = 0;
    transport->stream_generation = 0;
    if (accepted_fd >= 0 && close(accepted_fd) != 0) failed = 1;
    if (listener_fd >= 0 && close(listener_fd) != 0) failed = 1;
    return failed ? CL_HONDA_SETUP_TRANSPORT_CLOSE_FAILED
                  : CL_HONDA_SETUP_TRANSPORT_OK;
}

static int identity_matches(const CLHondaSetupTransport *transport,
                            uint64_t parent_generation,
                            uint64_t stream_generation) {
    return transport->parent_generation == parent_generation &&
           transport->stream_generation == stream_generation;
}

static int transport_deadline_after_ms(struct timespec *deadline,
                                       uint32_t timeout_ms) {
    if (clock_gettime(CLOCK_MONOTONIC, deadline) != 0) return 0;
    deadline->tv_sec += (time_t)(timeout_ms / 1000U);
    deadline->tv_nsec += (long)(timeout_ms % 1000U) * 1000000L;
    if (deadline->tv_nsec >= 1000000000L) {
        ++deadline->tv_sec;
        deadline->tv_nsec -= 1000000000L;
    }
    return 1;
}

static int transport_remaining_ms(const struct timespec *deadline,
                                  int *remaining_ms) {
    struct timespec now;
    int64_t seconds;
    int64_t nanoseconds;
    int64_t rounded_ms;
    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) return -1;
    seconds = (int64_t)deadline->tv_sec - (int64_t)now.tv_sec;
    nanoseconds = (int64_t)deadline->tv_nsec - (int64_t)now.tv_nsec;
    if (nanoseconds < 0) {
        --seconds;
        nanoseconds += 1000000000L;
    }
    if (seconds < 0 || (seconds == 0 && nanoseconds <= 0)) {
        *remaining_ms = 0;
        return 0;
    }
    rounded_ms = seconds * 1000 + (nanoseconds + 999999) / 1000000;
    *remaining_ms = rounded_ms > INT_MAX ? INT_MAX : (int)rounded_ms;
    return 1;
}

void cl_honda_setup_transport_init(CLHondaSetupTransport *transport) {
    if (!transport) return;
    transport->magic = CL_HONDA_SETUP_TRANSPORT_MAGIC;
    transport->state = CL_HONDA_SETUP_TRANSPORT_EMPTY;
    transport->listener_fd = -1;
    transport->accepted_fd = -1;
    transport->data_port = 0;
    transport->reserved = 0;
    transport->parent_generation = 0;
    transport->stream_generation = 0;
}

CLHondaSetupTransportResult cl_honda_setup_transport_prepare(
    CLHondaSetupTransport *transport, uint64_t parent_generation,
    uint64_t stream_generation, const char *bind_ipv4) {
    struct sockaddr_in address;
    socklen_t address_length = (socklen_t)sizeof(address);
    int listener_fd;
    if (!transport_valid(transport) || parent_generation == 0 ||
        stream_generation == 0 || !bind_ipv4)
        return CL_HONDA_SETUP_TRANSPORT_INVALID_ARGUMENT;
    if (transport->state != CL_HONDA_SETUP_TRANSPORT_EMPTY)
        return CL_HONDA_SETUP_TRANSPORT_INVALID_STATE;
    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_port = htons(0);
    if (inet_pton(AF_INET, bind_ipv4, &address.sin_addr) != 1 ||
        address.sin_addr.s_addr == htonl(INADDR_ANY))
        return CL_HONDA_SETUP_TRANSPORT_INVALID_ADDRESS;

    listener_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (listener_fd < 0) return CL_HONDA_SETUP_TRANSPORT_SOCKET_FAILED;
    if (!set_close_on_exec(listener_fd) || !set_nonblocking(listener_fd) ||
        bind(listener_fd, (const struct sockaddr *)&address,
             (socklen_t)sizeof(address)) != 0 ||
        listen(listener_fd, 1) != 0 ||
        getsockname(listener_fd, (struct sockaddr *)&address,
                    &address_length) != 0 || ntohs(address.sin_port) == 0) {
        (void)close(listener_fd);
        return CL_HONDA_SETUP_TRANSPORT_SOCKET_FAILED;
    }
    transport->listener_fd = listener_fd;
    transport->accepted_fd = -1;
    transport->data_port = ntohs(address.sin_port);
    transport->parent_generation = parent_generation;
    transport->stream_generation = stream_generation;
    transport->state = CL_HONDA_SETUP_TRANSPORT_PREPARED;
    return CL_HONDA_SETUP_TRANSPORT_OK;
}

uint16_t cl_honda_setup_transport_data_port(
    const CLHondaSetupTransport *transport) {
    if (!transport_valid(transport) ||
        transport->state == CL_HONDA_SETUP_TRANSPORT_EMPTY)
        return 0;
    return transport->data_port;
}

CLHondaSetupTransportResult cl_honda_setup_transport_commit(
    CLHondaSetupTransport *transport, uint64_t parent_generation,
    uint64_t stream_generation) {
    if (!transport_valid(transport) || parent_generation == 0 ||
        stream_generation == 0)
        return CL_HONDA_SETUP_TRANSPORT_INVALID_ARGUMENT;
    if (transport->state == CL_HONDA_SETUP_TRANSPORT_EMPTY)
        return CL_HONDA_SETUP_TRANSPORT_INVALID_STATE;
    if (!identity_matches(transport, parent_generation, stream_generation))
        return CL_HONDA_SETUP_TRANSPORT_STALE_GENERATION;
    transport->state = CL_HONDA_SETUP_TRANSPORT_COMMITTED;
    return CL_HONDA_SETUP_TRANSPORT_OK;
}

CLHondaSetupTransportResult cl_honda_setup_transport_accept(
    CLHondaSetupTransport *transport, uint64_t parent_generation,
    uint64_t stream_generation, uint32_t timeout_ms,
    CLHondaSetupTransportAuthorizePeerFn authorize_peer,
    void *authorization_context) {
    struct pollfd poll_fd;
    struct sockaddr_in peer;
    struct timespec deadline;
    socklen_t peer_length = (socklen_t)sizeof(peer);
    int poll_result;
    int accepted_fd;
    int remaining_ms;
    if (!transport_valid(transport) || parent_generation == 0 ||
        stream_generation == 0 ||
        timeout_ms > CL_HONDA_SETUP_TRANSPORT_MAX_ACCEPT_TIMEOUT_MS)
        return CL_HONDA_SETUP_TRANSPORT_INVALID_ARGUMENT;
    if (transport->state != CL_HONDA_SETUP_TRANSPORT_COMMITTED)
        return CL_HONDA_SETUP_TRANSPORT_INVALID_STATE;
    if (!identity_matches(transport, parent_generation, stream_generation))
        return CL_HONDA_SETUP_TRANSPORT_STALE_GENERATION;
    if (transport->accepted_fd >= 0)
        return CL_HONDA_SETUP_TRANSPORT_INVALID_STATE;
    if (!authorize_peer)
        return CL_HONDA_SETUP_TRANSPORT_AUTHORITY_UNAVAILABLE;

    poll_fd.fd = transport->listener_fd;
    poll_fd.events = POLLIN;
    if (!transport_deadline_after_ms(&deadline, timeout_ms))
        return CL_HONDA_SETUP_TRANSPORT_CLOCK_FAILED;
    for (;;) {
        int remaining_status = transport_remaining_ms(&deadline,
                                                      &remaining_ms);
        if (remaining_status < 0)
            return CL_HONDA_SETUP_TRANSPORT_CLOCK_FAILED;
        if (remaining_status == 0 && timeout_ms != 0)
            return CL_HONDA_SETUP_TRANSPORT_TIMEOUT;
        poll_fd.revents = 0;
        poll_result = poll(&poll_fd, 1, remaining_ms);
        if (poll_result == 0) return CL_HONDA_SETUP_TRANSPORT_TIMEOUT;
        if (poll_result < 0)
            return errno == EINTR ? CL_HONDA_SETUP_TRANSPORT_INTERRUPTED
                                  : CL_HONDA_SETUP_TRANSPORT_ACCEPT_FAILED;
        if ((poll_fd.revents & POLLIN) == 0)
            return CL_HONDA_SETUP_TRANSPORT_ACCEPT_FAILED;

        peer_length = (socklen_t)sizeof(peer);
        accepted_fd = accept(transport->listener_fd,
                             (struct sockaddr *)&peer, &peer_length);
        if (accepted_fd >= 0) break;
        if (errno == EINTR) return CL_HONDA_SETUP_TRANSPORT_INTERRUPTED;
        if (errno == EAGAIN || errno == EWOULDBLOCK) {
            if (timeout_ms == 0)
                return CL_HONDA_SETUP_TRANSPORT_TIMEOUT;
            continue;
        }
        return CL_HONDA_SETUP_TRANSPORT_ACCEPT_FAILED;
    }
    if (!set_close_on_exec(accepted_fd)) {
        (void)close(accepted_fd);
        return CL_HONDA_SETUP_TRANSPORT_SOCKET_FAILED;
    }
    {
        int32_t authorization = authorize_peer(
            authorization_context, accepted_fd, parent_generation,
            stream_generation);
        if (authorization != 1) {
            int close_failed = close(accepted_fd) != 0;
            if (authorization != 0)
                return close_failed ? CL_HONDA_SETUP_TRANSPORT_CLOSE_FAILED
                                    : CL_HONDA_SETUP_TRANSPORT_AUTHORITY_UNAVAILABLE;
            return close_failed ? CL_HONDA_SETUP_TRANSPORT_CLOSE_FAILED
                                : CL_HONDA_SETUP_TRANSPORT_PEER_REJECTED;
        }
    }
    transport->accepted_fd = accepted_fd;
    return CL_HONDA_SETUP_TRANSPORT_OK;
}

int32_t cl_honda_setup_transport_borrow_fd(
    const CLHondaSetupTransport *transport, uint64_t parent_generation,
    uint64_t stream_generation) {
    if (!transport_valid(transport) ||
        !identity_matches(transport, parent_generation, stream_generation) ||
        transport->state != CL_HONDA_SETUP_TRANSPORT_COMMITTED)
        return -1;
    return transport->accepted_fd;
}

CLHondaSetupTransportResult cl_honda_setup_transport_rollback(
    CLHondaSetupTransport *transport, uint64_t parent_generation,
    uint64_t stream_generation) {
    if (!transport_valid(transport) || parent_generation == 0 ||
        stream_generation == 0)
        return CL_HONDA_SETUP_TRANSPORT_INVALID_ARGUMENT;
    if (transport->state == CL_HONDA_SETUP_TRANSPORT_EMPTY)
        return CL_HONDA_SETUP_TRANSPORT_OK;
    if (!identity_matches(transport, parent_generation, stream_generation))
        return CL_HONDA_SETUP_TRANSPORT_STALE_GENERATION;
    if (transport->state != CL_HONDA_SETUP_TRANSPORT_PREPARED)
        return CL_HONDA_SETUP_TRANSPORT_INVALID_STATE;
    return close_owned_resources(transport);
}

CLHondaSetupTransportResult cl_honda_setup_transport_withdraw_stream(
    CLHondaSetupTransport *transport, uint64_t parent_generation,
    uint64_t stream_generation) {
    if (!transport_valid(transport) || parent_generation == 0 ||
        stream_generation == 0)
        return CL_HONDA_SETUP_TRANSPORT_INVALID_ARGUMENT;
    if (transport->state == CL_HONDA_SETUP_TRANSPORT_EMPTY)
        return CL_HONDA_SETUP_TRANSPORT_OK;
    if (!identity_matches(transport, parent_generation, stream_generation))
        return CL_HONDA_SETUP_TRANSPORT_STALE_GENERATION;
    if (transport->state != CL_HONDA_SETUP_TRANSPORT_COMMITTED)
        return CL_HONDA_SETUP_TRANSPORT_INVALID_STATE;
    return close_owned_resources(transport);
}

CLHondaSetupTransportResult cl_honda_setup_transport_withdraw_parent(
    CLHondaSetupTransport *transport, uint64_t parent_generation) {
    if (!transport_valid(transport) || parent_generation == 0)
        return CL_HONDA_SETUP_TRANSPORT_INVALID_ARGUMENT;
    if (transport->state == CL_HONDA_SETUP_TRANSPORT_EMPTY)
        return CL_HONDA_SETUP_TRANSPORT_OK;
    if (transport->parent_generation != parent_generation)
        return CL_HONDA_SETUP_TRANSPORT_STALE_GENERATION;
    return close_owned_resources(transport);
}

static int setup_adapter_valid(
    const CLHondaSetupTransportSetupAdapter *adapter) {
    return adapter && adapter->magic == CL_HONDA_SETUP_TRANSPORT_SETUP_MAGIC &&
           transport_valid(&adapter->transport) &&
           adapter->authority_delegate.factory_setup &&
           adapter->authority_delegate.validate_type111 &&
           adapter->authorize_peer;
}

static void setup_adapter_clear_transaction(
    CLHondaSetupTransportSetupAdapter *adapter) {
    memset(&adapter->candidate, 0, sizeof(adapter->candidate));
    adapter->transaction_pending = 0;
    adapter->response_serialized = 0;
    adapter->response_delivered = 0;
}

static int32_t setup_adapter_factory_setup(
    void *context, const CLNativeSetupRequest *request,
    const void **response_entry) {
    CLHondaSetupTransportSetupAdapter *adapter =
        (CLHondaSetupTransportSetupAdapter *)context;
    if (!setup_adapter_valid(adapter)) return -1;
    return adapter->authority_delegate.factory_setup(
        adapter->authority_delegate.context, request, response_entry);
}

static CLNativeReadiness setup_adapter_validate_type111(
    void *context, const CLNativeSetupRequest *request) {
    CLHondaSetupTransportSetupAdapter *adapter =
        (CLHondaSetupTransportSetupAdapter *)context;
    if (!setup_adapter_valid(adapter))
        return CL_NATIVE_READINESS_AUTHORITY_UNAVAILABLE;
    return adapter->authority_delegate.validate_type111(
        adapter->authority_delegate.context, request);
}

static CLNativePrepareStatus setup_adapter_prepare_type111(
    void *context, const CLNativeSetupRequest *request, void **transaction,
    const void **candidate_entry) {
    CLHondaSetupTransportSetupAdapter *adapter =
        (CLHondaSetupTransportSetupAdapter *)context;
    CLHondaSetupTransportResult result;
    if (transaction) *transaction = 0;
    if (candidate_entry) *candidate_entry = 0;
    if (!setup_adapter_valid(adapter) || !request || !transaction ||
        !candidate_entry || request->stream_type != 111 ||
        !request->parent_session || !request->parent_generation ||
        !request->stream_connection || !request->stream_generation ||
        !request->accepted_auxiliary_capability)
        return CL_NATIVE_PREPARE_ERROR;
    if (adapter->transaction_pending ||
        adapter->transport.state != CL_HONDA_SETUP_TRANSPORT_EMPTY)
        return CL_NATIVE_PREPARE_NOT_READY;
    result = cl_honda_setup_transport_prepare(
        &adapter->transport, request->parent_generation,
        request->stream_generation, adapter->bind_ipv4);
    if (result != CL_HONDA_SETUP_TRANSPORT_OK)
        return result == CL_HONDA_SETUP_TRANSPORT_SOCKET_FAILED
                   ? CL_NATIVE_PREPARE_ALLOCATION_FAILED
                   : CL_NATIVE_PREPARE_ERROR;

    adapter->candidate.magic = CL_HONDA_SETUP_TRANSPORT_CANDIDATE_MAGIC;
    adapter->candidate.data_port = adapter->transport.data_port;
    adapter->candidate.reserved = 0;
    adapter->candidate.parent_generation = request->parent_generation;
    adapter->candidate.stream_generation = request->stream_generation;
    adapter->transaction_pending = 1;
    *transaction = adapter;
    *candidate_entry = &adapter->candidate;
    return CL_NATIVE_PREPARE_READY;
}

static int32_t setup_adapter_commit_type111(void *context,
                                            void *transaction) {
    CLHondaSetupTransportSetupAdapter *adapter =
        (CLHondaSetupTransportSetupAdapter *)context;
    if (!setup_adapter_valid(adapter) || transaction != adapter ||
        !adapter->transaction_pending ||
        adapter->transport.state != CL_HONDA_SETUP_TRANSPORT_PREPARED)
        return -1;
    /* CLNativeSetupOps commit follows private serialization. Keep the
     * listener uncommitted until the bridge reports complete response delivery. */
    adapter->response_serialized = 1;
    return 0;
}

static int32_t setup_adapter_enable_type111(void *context,
                                             uint64_t parent_generation,
                                             uint64_t stream_generation) {
    CLHondaSetupTransportSetupAdapter *adapter =
        (CLHondaSetupTransportSetupAdapter *)context;
    CLHondaSetupTransportResult result;
    if (!setup_adapter_valid(adapter) || !adapter->transaction_pending ||
        !adapter->response_serialized || adapter->response_delivered ||
        adapter->candidate.parent_generation != parent_generation ||
        adapter->candidate.stream_generation != stream_generation)
        return -1;
    result = cl_honda_setup_transport_commit(
        &adapter->transport, parent_generation, stream_generation);
    if (result != CL_HONDA_SETUP_TRANSPORT_OK) return -1;
    adapter->response_delivered = 1;
    return 0;
}

static int32_t setup_adapter_withdraw_identity(
    CLHondaSetupTransportSetupAdapter *adapter, uint64_t parent_generation,
    uint64_t stream_generation) {
    CLHondaSetupTransportResult result;
    if (!setup_adapter_valid(adapter) || !parent_generation ||
        !stream_generation)
        return -1;
    if (!adapter->transaction_pending &&
        adapter->transport.state == CL_HONDA_SETUP_TRANSPORT_EMPTY)
        return 0;
    if (adapter->candidate.parent_generation != parent_generation ||
        adapter->candidate.stream_generation != stream_generation)
        return -1;
    if (adapter->transport.state == CL_HONDA_SETUP_TRANSPORT_PREPARED)
        result = cl_honda_setup_transport_rollback(
            &adapter->transport, parent_generation, stream_generation);
    else
        result = cl_honda_setup_transport_withdraw_stream(
            &adapter->transport, parent_generation, stream_generation);
    if (result == CL_HONDA_SETUP_TRANSPORT_OK ||
        adapter->transport.state == CL_HONDA_SETUP_TRANSPORT_EMPTY)
        setup_adapter_clear_transaction(adapter);
    return result == CL_HONDA_SETUP_TRANSPORT_OK ? 0 : -1;
}

static void setup_adapter_rollback_type111(void *context, void *transaction,
                                            const void *candidate_entry) {
    CLHondaSetupTransportSetupAdapter *adapter =
        (CLHondaSetupTransportSetupAdapter *)context;
    if (!setup_adapter_valid(adapter) ||
        (transaction && transaction != adapter) ||
        (candidate_entry && candidate_entry != &adapter->candidate))
        return;
    if (!adapter->transaction_pending) return;
    (void)setup_adapter_withdraw_identity(
        adapter, adapter->candidate.parent_generation,
        adapter->candidate.stream_generation);
}

static int32_t setup_adapter_withdraw_type111(void *context,
                                              uint64_t parent_generation,
                                              uint64_t stream_generation) {
    return setup_adapter_withdraw_identity(
        (CLHondaSetupTransportSetupAdapter *)context, parent_generation,
        stream_generation);
}

static int32_t setup_adapter_withdraw_parent_type111(
    void *context, uint64_t parent_generation) {
    CLHondaSetupTransportSetupAdapter *adapter =
        (CLHondaSetupTransportSetupAdapter *)context;
    CLHondaSetupTransportResult result;
    if (!setup_adapter_valid(adapter) || !parent_generation) return -1;
    if (!adapter->transaction_pending &&
        adapter->transport.state == CL_HONDA_SETUP_TRANSPORT_EMPTY)
        return 0;
    if (adapter->candidate.parent_generation != parent_generation)
        return -1;
    result = cl_honda_setup_transport_withdraw_parent(
        &adapter->transport, parent_generation);
    if (result == CL_HONDA_SETUP_TRANSPORT_OK ||
        adapter->transport.state == CL_HONDA_SETUP_TRANSPORT_EMPTY)
        setup_adapter_clear_transaction(adapter);
    return result == CL_HONDA_SETUP_TRANSPORT_OK ? 0 : -1;
}

CLHondaSetupTransportResult cl_honda_setup_transport_setup_adapter_init(
    CLHondaSetupTransportSetupAdapter *adapter,
    const CLNativeSetupOps *authority_delegate, const char *bind_ipv4,
    CLHondaSetupTransportAuthorizePeerFn authorize_peer,
    void *authorization_context, CLNativeSetupOps *out_ops) {
    struct in_addr address;
    size_t bind_length;
    if (!adapter || !authority_delegate || !out_ops || !bind_ipv4)
        return CL_HONDA_SETUP_TRANSPORT_INVALID_ARGUMENT;
    if (!authority_delegate->factory_setup ||
        !authority_delegate->validate_type111 || !authorize_peer)
        return CL_HONDA_SETUP_TRANSPORT_AUTHORITY_UNAVAILABLE;
    bind_length = strlen(bind_ipv4);
    if (bind_length == 0 ||
        bind_length >= CL_HONDA_SETUP_TRANSPORT_IPV4_TEXT_MAX ||
        inet_pton(AF_INET, bind_ipv4, &address) != 1 ||
        address.s_addr == htonl(INADDR_ANY))
        return CL_HONDA_SETUP_TRANSPORT_INVALID_ADDRESS;

    memset(adapter, 0, sizeof(*adapter));
    cl_honda_setup_transport_init(&adapter->transport);
    memcpy(adapter->bind_ipv4, bind_ipv4, bind_length + 1);
    adapter->authority_delegate.context = authority_delegate->context;
    adapter->authority_delegate.factory_setup =
        authority_delegate->factory_setup;
    adapter->authority_delegate.validate_type111 =
        authority_delegate->validate_type111;
    adapter->authorize_peer = authorize_peer;
    adapter->authorization_context = authorization_context;
    adapter->magic = CL_HONDA_SETUP_TRANSPORT_SETUP_MAGIC;

    memset(out_ops, 0, sizeof(*out_ops));
    out_ops->context = adapter;
    out_ops->factory_setup = setup_adapter_factory_setup;
    out_ops->validate_type111 = setup_adapter_validate_type111;
    out_ops->prepare_type111 = setup_adapter_prepare_type111;
    out_ops->commit_type111 = setup_adapter_commit_type111;
    out_ops->enable_type111 = setup_adapter_enable_type111;
    out_ops->rollback_type111 = setup_adapter_rollback_type111;
    out_ops->withdraw_type111 = setup_adapter_withdraw_type111;
    out_ops->withdraw_parent_type111 =
        setup_adapter_withdraw_parent_type111;
    return CL_HONDA_SETUP_TRANSPORT_OK;
}

CLHondaSetupTransportResult cl_honda_setup_transport_candidate_data_port(
    const void *candidate_entry, uint64_t parent_generation,
    uint64_t stream_generation, uint16_t *out_port) {
    const CLHondaSetupTransportCandidate *candidate =
        (const CLHondaSetupTransportCandidate *)candidate_entry;
    if (!candidate || !out_port || !parent_generation || !stream_generation)
        return CL_HONDA_SETUP_TRANSPORT_INVALID_ARGUMENT;
    *out_port = 0;
    if (candidate->magic != CL_HONDA_SETUP_TRANSPORT_CANDIDATE_MAGIC)
        return CL_HONDA_SETUP_TRANSPORT_INVALID_ARGUMENT;
    if (candidate->parent_generation != parent_generation ||
        candidate->stream_generation != stream_generation)
        return CL_HONDA_SETUP_TRANSPORT_STALE_GENERATION;
    if (!candidate->data_port)
        return CL_HONDA_SETUP_TRANSPORT_INVALID_STATE;
    *out_port = candidate->data_port;
    return CL_HONDA_SETUP_TRANSPORT_OK;
}

CLHondaSetupTransportResult cl_honda_setup_transport_setup_accept(
    CLHondaSetupTransportSetupAdapter *adapter, uint64_t parent_generation,
    uint64_t stream_generation, uint32_t timeout_ms) {
    if (!setup_adapter_valid(adapter) || !adapter->response_delivered ||
        adapter->candidate.parent_generation != parent_generation ||
        adapter->candidate.stream_generation != stream_generation)
        return CL_HONDA_SETUP_TRANSPORT_INVALID_STATE;
    return cl_honda_setup_transport_accept(
        &adapter->transport, parent_generation, stream_generation, timeout_ms,
        adapter->authorize_peer, adapter->authorization_context);
}
