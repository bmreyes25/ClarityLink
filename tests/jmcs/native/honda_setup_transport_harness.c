#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "../../../src/claritylink-jmcs/native/honda_setup_transport.h"
#include "../../../src/claritylink-jmcs/native/honda_setup_bridge.h"

static int connect_loopback(uint16_t port) {
    struct sockaddr_in address;
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    assert(fd >= 0);
    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = htons(port);
    assert(connect(fd, (const struct sockaddr *)&address, sizeof(address)) == 0);
    return fd;
}

static void assert_closed(int fd) {
    errno = 0;
    assert(fcntl(fd, F_GETFD, 0) == -1);
    assert(errno == EBADF);
}

typedef struct MockPeerAuthority {
    uint64_t parent_generation;
    uint64_t stream_generation;
    int32_t authorized;
    int32_t calls;
} MockPeerAuthority;

typedef struct MockFactory {
    int32_t type110_calls;
    const void *type110_response;
    int32_t authority_ready;
    int32_t media_prepare_calls;
    int32_t media_commit_calls;
    int32_t media_enable_calls;
    int32_t media_rollback_calls;
    int32_t media_withdraw_calls;
    int32_t media_parent_withdraw_calls;
    int32_t media_candidate_token;
} MockFactory;

typedef struct MockBridgeContext {
    CLNativeSetupRequest request;
    int32_t stock_response_token;
    int32_t candidate_response_token;
    int32_t original_calls;
    int32_t released_responses;
    uint16_t candidate_port;
} MockBridgeContext;

static int32_t authorize_mock_peer(void *context, int32_t accepted_fd,
                                   uint64_t parent_generation,
                                   uint64_t stream_generation) {
    MockPeerAuthority *authority = (MockPeerAuthority *)context;
    assert(authority != NULL);
    assert(accepted_fd >= 0);
    ++authority->calls;
    return authority->authorized &&
                   authority->parent_generation == parent_generation &&
                   authority->stream_generation == stream_generation
               ? 1
               : 0;
}

static int32_t mock_factory_setup(void *context,
                                 const CLNativeSetupRequest *request,
                                 const void **response_entry) {
    MockFactory *factory = (MockFactory *)context;
    assert(factory != NULL);
    assert(request != NULL && request->stream_type == 110);
    assert(response_entry != NULL);
    ++factory->type110_calls;
    *response_entry = factory->type110_response;
    return 0;
}

static CLNativeReadiness mock_validate_type111(
    void *context, const CLNativeSetupRequest *request) {
    MockFactory *factory = (MockFactory *)context;
    assert(factory != NULL);
    assert(request != NULL && request->stream_type == 111);
    if (!factory->authority_ready ||
        !request->accepted_auxiliary_capability)
        return CL_NATIVE_READINESS_AUTHORITY_UNAVAILABLE;
    return CL_NATIVE_READINESS_READY;
}

static CLNativePrepareStatus mock_prepare_type111(
    void *context, const CLNativeSetupRequest *request, void **transaction,
    const void **candidate_entry) {
    MockFactory *factory = (MockFactory *)context;
    assert(factory != NULL && request != NULL && request->stream_type == 111);
    assert(transaction != NULL && candidate_entry != NULL);
    ++factory->media_prepare_calls;
    *transaction = factory;
    *candidate_entry = &factory->media_candidate_token;
    return CL_NATIVE_PREPARE_READY;
}

static int32_t mock_commit_type111(void *context, void *transaction) {
    MockFactory *factory = (MockFactory *)context;
    assert(factory != NULL && transaction == factory);
    ++factory->media_commit_calls;
    return 0;
}

static int32_t mock_enable_type111(void *context, uint64_t parent_generation,
                                   uint64_t stream_generation) {
    MockFactory *factory = (MockFactory *)context;
    assert(factory != NULL && parent_generation != 0 && stream_generation != 0);
    ++factory->media_enable_calls;
    return 0;
}

static void mock_rollback_type111(void *context, void *transaction,
                                  const void *candidate_entry) {
    MockFactory *factory = (MockFactory *)context;
    assert(factory != NULL && transaction == factory);
    assert(candidate_entry == &factory->media_candidate_token);
    ++factory->media_rollback_calls;
}

static int32_t mock_withdraw_type111(void *context,
                                     uint64_t parent_generation,
                                     uint64_t stream_generation) {
    MockFactory *factory = (MockFactory *)context;
    assert(factory != NULL && parent_generation != 0 && stream_generation != 0);
    ++factory->media_withdraw_calls;
    return 0;
}

static int32_t mock_withdraw_parent_type111(void *context,
                                           uint64_t parent_generation) {
    MockFactory *factory = (MockFactory *)context;
    assert(factory != NULL && parent_generation != 0);
    ++factory->media_parent_withdraw_calls;
    return 0;
}

static int32_t admit_mock_peer(void *context, uint64_t parent_generation,
                               uint64_t stream_generation) {
    int32_t *calls = (int32_t *)context;
    assert(calls != NULL && parent_generation != 0 && stream_generation != 0);
    ++*calls;
    return 1;
}

static int32_t mock_bridge_original_setup(
    void *opaque_session, const void *opaque_request,
    void **response_dictionary_out) {
    MockBridgeContext *bridge = (MockBridgeContext *)opaque_session;
    assert(bridge != NULL && opaque_request == &bridge->request);
    assert(response_dictionary_out != NULL);
    ++bridge->original_calls;
    *response_dictionary_out = &bridge->stock_response_token;
    return 0;
}

static CLHondaExtractStatus mock_bridge_extract_type111(
    void *context, void *receiver_session, const void *request_dictionary,
    CLNativeSetupRequest *out_request, size_t *out_type111_count) {
    MockBridgeContext *bridge = (MockBridgeContext *)context;
    assert(bridge != NULL && receiver_session == bridge);
    assert(request_dictionary == &bridge->request);
    assert(out_request != NULL && out_type111_count != NULL);
    *out_request = bridge->request;
    *out_type111_count = 1;
    return CL_HONDA_EXTRACT_ONE_TYPE111;
}

static int32_t mock_bridge_build_response_candidate(
    void *context, const void *stock_response,
    const void *type111_response_entry, void **out_candidate_response) {
    MockBridgeContext *bridge = (MockBridgeContext *)context;
    assert(bridge != NULL);
    assert(stock_response == &bridge->stock_response_token);
    assert(out_candidate_response != NULL);
    if (cl_honda_setup_transport_candidate_data_port(
            type111_response_entry, bridge->request.parent_generation,
            bridge->request.stream_generation, &bridge->candidate_port) !=
        CL_HONDA_SETUP_TRANSPORT_OK)
        return -1;
    *out_candidate_response = &bridge->candidate_response_token;
    return 0;
}

static void mock_bridge_release_response(void *context, void *response) {
    MockBridgeContext *bridge = (MockBridgeContext *)context;
    assert(bridge != NULL);
    assert(response == &bridge->stock_response_token ||
           response == &bridge->candidate_response_token);
    ++bridge->released_responses;
}

int main(void) {
    CLHondaSetupTransport transport;
    uint16_t port;
    int peer_fd;
    int listener_fd;
    int accepted_fd;
    MockPeerAuthority authority = {7, 11, 0, 0};
    MockPeerAuthority setup_authority = {77, 71, 1, 0};
    MockFactory factory = {.authority_ready = 1};
    CLHondaSetupTransportSetupAdapter setup_adapter;
    CLHondaSetupTransportSetupAdapter bridge_adapter;
    CLNativeSetupOps authority_delegate;
    CLNativeSetupOps setup_ops;
    CLHondaSetupBridgeBindings bridge_bindings;
    CLHondaSetupBridgeResult bridge_result;
    MockBridgeContext bridge;
    CLNativeSetupRequest requests[2];
    CLNativeSetupResult results[2];
    uint16_t candidate_port;
    int type110_response_token = 110;
    int factory_fallback_token = -1;
    int32_t peer_admission_calls = 0;

    cl_honda_setup_transport_init(&transport);
    assert(cl_honda_setup_transport_prepare(&transport, 1, 1, NULL) ==
           CL_HONDA_SETUP_TRANSPORT_INVALID_ARGUMENT);
    assert(cl_honda_setup_transport_prepare(&transport, 1, 1, "0.0.0.0") ==
           CL_HONDA_SETUP_TRANSPORT_INVALID_ADDRESS);
    assert(cl_honda_setup_transport_data_port(&transport) == 0);
    assert(cl_honda_setup_transport_prepare(&transport, 1, 1, "127.0.0.1") ==
           CL_HONDA_SETUP_TRANSPORT_OK);
    listener_fd = transport.listener_fd;
    assert((fcntl(listener_fd, F_GETFD, 0) & FD_CLOEXEC) != 0);
    assert((fcntl(listener_fd, F_GETFL, 0) & O_NONBLOCK) != 0);
    port = cl_honda_setup_transport_data_port(&transport);
    assert(port != 0);
    assert(cl_honda_setup_transport_accept(&transport, 1, 1, 0,
                                            authorize_mock_peer, &authority) ==
           CL_HONDA_SETUP_TRANSPORT_INVALID_STATE);
    assert(cl_honda_setup_transport_commit(&transport, 1, 2) ==
           CL_HONDA_SETUP_TRANSPORT_STALE_GENERATION);
    assert(cl_honda_setup_transport_rollback(&transport, 2, 1) ==
           CL_HONDA_SETUP_TRANSPORT_STALE_GENERATION);
    assert(cl_honda_setup_transport_data_port(&transport) == port);
    assert(cl_honda_setup_transport_rollback(&transport, 1, 1) ==
           CL_HONDA_SETUP_TRANSPORT_OK);
    assert_closed(listener_fd);
    assert(cl_honda_setup_transport_data_port(&transport) == 0);

    assert(cl_honda_setup_transport_prepare(&transport, 7, 11, "127.0.0.1") ==
           CL_HONDA_SETUP_TRANSPORT_OK);
    port = cl_honda_setup_transport_data_port(&transport);
    assert(port != 0);
    assert(cl_honda_setup_transport_commit(&transport, 7, 11) ==
           CL_HONDA_SETUP_TRANSPORT_OK);
    listener_fd = transport.listener_fd;
    assert(cl_honda_setup_transport_commit(&transport, 7, 11) ==
           CL_HONDA_SETUP_TRANSPORT_OK);
    peer_fd = connect_loopback(port);
    assert(cl_honda_setup_transport_accept(&transport, 7, 11, 1000, NULL,
                                            &authority) ==
           CL_HONDA_SETUP_TRANSPORT_AUTHORITY_UNAVAILABLE);
    assert(cl_honda_setup_transport_accept(&transport, 7, 11, 1000,
                                            authorize_mock_peer, &authority) ==
           CL_HONDA_SETUP_TRANSPORT_PEER_REJECTED);
    assert(cl_honda_setup_transport_borrow_fd(&transport, 7, 11) == -1);
    assert(authority.calls == 1);
    close(peer_fd);
    authority.authorized = 1;
    peer_fd = connect_loopback(port);
    assert(cl_honda_setup_transport_accept(&transport, 7, 11, 1000,
                                            authorize_mock_peer, &authority) ==
           CL_HONDA_SETUP_TRANSPORT_OK);
    accepted_fd = cl_honda_setup_transport_borrow_fd(&transport, 7, 11);
    assert(accepted_fd >= 0);
    assert((fcntl(accepted_fd, F_GETFD, 0) & FD_CLOEXEC) != 0);
    assert(cl_honda_setup_transport_accept(&transport, 7, 11, 0,
                                            authorize_mock_peer, &authority) ==
           CL_HONDA_SETUP_TRANSPORT_INVALID_STATE);
    assert(cl_honda_setup_transport_accept(
               &transport, 7, 11,
               CL_HONDA_SETUP_TRANSPORT_MAX_ACCEPT_TIMEOUT_MS + 1,
               authorize_mock_peer, &authority) ==
           CL_HONDA_SETUP_TRANSPORT_INVALID_ARGUMENT);
    assert(cl_honda_setup_transport_withdraw_stream(&transport, 8, 11) ==
           CL_HONDA_SETUP_TRANSPORT_STALE_GENERATION);
    assert(cl_honda_setup_transport_borrow_fd(&transport, 7, 11) == accepted_fd);
    assert(cl_honda_setup_transport_withdraw_stream(&transport, 7, 11) ==
           CL_HONDA_SETUP_TRANSPORT_OK);
    assert_closed(accepted_fd);
    assert_closed(listener_fd);
    close(peer_fd);
    assert(cl_honda_setup_transport_data_port(&transport) == 0);

    assert(cl_honda_setup_transport_prepare(&transport, 9, 12, "127.0.0.1") ==
           CL_HONDA_SETUP_TRANSPORT_OK);
    listener_fd = transport.listener_fd;
    port = cl_honda_setup_transport_data_port(&transport);
    assert(cl_honda_setup_transport_commit(&transport, 9, 12) ==
           CL_HONDA_SETUP_TRANSPORT_OK);
    authority.parent_generation = 9;
    authority.stream_generation = 12;
    assert(cl_honda_setup_transport_accept(&transport, 9, 12, 0,
                                            authorize_mock_peer, &authority) ==
           CL_HONDA_SETUP_TRANSPORT_TIMEOUT);
    /* Delayed work from the first stream must not see the next socket. */
    peer_fd = connect_loopback(port);
    assert(cl_honda_setup_transport_accept(&transport, 9, 12, 1000,
                                            authorize_mock_peer, &authority) ==
           CL_HONDA_SETUP_TRANSPORT_OK);
    assert(cl_honda_setup_transport_borrow_fd(&transport, 7, 11) == -1);
    assert(cl_honda_setup_transport_borrow_fd(&transport, 7, 12) == -1);
    assert(cl_honda_setup_transport_borrow_fd(&transport, 9, 11) == -1);
    accepted_fd = cl_honda_setup_transport_borrow_fd(&transport, 9, 12);
    assert(accepted_fd >= 0);
    {
        char marker = 0;
        struct pollfd ready = {accepted_fd, POLLIN, 0};
        assert(write(peer_fd, "B", 1) == 1);
        assert(poll(&ready, 1, 1000) == 1 && (ready.revents & POLLIN));
        assert(read(accepted_fd, &marker, 1) == 1 && marker == 'B');
    }
    close(peer_fd);
    assert(cl_honda_setup_transport_withdraw_parent(&transport, 9) ==
           CL_HONDA_SETUP_TRANSPORT_OK);
    assert_closed(accepted_fd);
    assert(cl_honda_setup_transport_borrow_fd(&transport, 9, 12) == -1);
    assert_closed(listener_fd);
    assert(cl_honda_setup_transport_data_port(&transport) == 0);

    assert(cl_honda_setup_transport_prepare(&transport, 13, 14, "127.0.0.1") ==
           CL_HONDA_SETUP_TRANSPORT_OK);
    listener_fd = transport.listener_fd;
    port = cl_honda_setup_transport_data_port(&transport);
    assert(cl_honda_setup_transport_withdraw_parent(&transport, 13) ==
           CL_HONDA_SETUP_TRANSPORT_OK);
    assert_closed(listener_fd);
    assert(cl_honda_setup_transport_data_port(&transport) == 0);

    assert(cl_honda_setup_transport_prepare(&transport, 15, 16, "not-an-ip") ==
           CL_HONDA_SETUP_TRANSPORT_INVALID_ADDRESS);
    assert(cl_honda_setup_transport_data_port(&transport) == 0);

    /* Exercise the real project-owned CLNativeSetupOps transaction contract:
     * preserve the factory Type110 response, stage Type111 transport, keep
     * accept disabled through serialization, then enable after delivery. */
    factory.type110_response = &type110_response_token;
    memset(&authority_delegate, 0, sizeof(authority_delegate));
    authority_delegate.context = &factory;
    authority_delegate.factory_setup = mock_factory_setup;
    authority_delegate.validate_type111 = mock_validate_type111;
    authority_delegate.prepare_type111 = mock_prepare_type111;
    authority_delegate.commit_type111 = mock_commit_type111;
    authority_delegate.enable_type111 = mock_enable_type111;
    authority_delegate.rollback_type111 = mock_rollback_type111;
    authority_delegate.withdraw_type111 = mock_withdraw_type111;
    authority_delegate.withdraw_parent_type111 =
        mock_withdraw_parent_type111;
    assert(cl_honda_setup_transport_setup_adapter_init(
               &setup_adapter, &authority_delegate, "127.0.0.1",
               authorize_mock_peer, &setup_authority, admit_mock_peer,
               &peer_admission_calls, &setup_ops) ==
           CL_HONDA_SETUP_TRANSPORT_OK);

    memset(requests, 0, sizeof(requests));
    requests[0].stream_type = 110;
    requests[0].parent_session = &factory;
    requests[0].parent_generation = 77;
    requests[0].stream_connection = &type110_response_token;
    requests[0].stream_generation = 70;
    requests[0].opaque_request = &type110_response_token;
    requests[1].stream_type = 111;
    requests[1].parent_session = &factory;
    requests[1].parent_generation = 77;
    requests[1].stream_connection = &factory_fallback_token;
    requests[1].stream_generation = 71;
    requests[1].accepted_auxiliary_capability = &factory;
    requests[1].opaque_request = &factory_fallback_token;
    assert(cl_native_setup_dispatch_batch(
               requests, 2, &factory_fallback_token, &setup_ops, results) ==
           CL_NATIVE_SETUP_BATCH_COMPLETED);
    assert(factory.type110_calls == 1);
    assert(results[0].code == CL_NATIVE_SETUP_STOCK_HANDLED);
    assert(results[0].response_entry == &type110_response_token);
    assert(results[1].code == CL_NATIVE_SETUP_TYPE111_PREPARED);
    assert(cl_honda_setup_transport_candidate_data_port(
               results[1].candidate_entry, 77, 71, &candidate_port) ==
           CL_HONDA_SETUP_TRANSPORT_OK);
    assert(candidate_port != 0);
    {
        const void *media_candidate = NULL;
        assert(cl_honda_setup_transport_candidate_media_entry(
                   results[1].candidate_entry, 77, 71, &media_candidate) ==
               CL_HONDA_SETUP_TRANSPORT_OK);
        assert(media_candidate == &factory.media_candidate_token);
    }
    assert(factory.media_prepare_calls == 1);
    assert(setup_adapter.transport.state == CL_HONDA_SETUP_TRANSPORT_PREPARED);
    assert(cl_honda_setup_transport_setup_accept(
               &setup_adapter, 77, 71, 0) ==
           CL_HONDA_SETUP_TRANSPORT_INVALID_STATE);
    assert(cl_native_setup_finalize_type111(&results[1], 1) ==
           CL_NATIVE_SETUP_TYPE111_COMMITTED);
    assert(setup_adapter.response_serialized == 1);
    assert(factory.media_commit_calls == 1);
    assert(setup_adapter.transport.state == CL_HONDA_SETUP_TRANSPORT_PREPARED);
    assert(cl_honda_setup_transport_setup_accept(
               &setup_adapter, 77, 71, 0) ==
           CL_HONDA_SETUP_TRANSPORT_INVALID_STATE);
    assert(setup_ops.enable_type111(setup_ops.context, 77, 71) == 0);
    assert(setup_adapter.response_delivered == 1);
    assert(factory.media_enable_calls == 1);
    peer_fd = connect_loopback(candidate_port);
    assert(cl_honda_setup_transport_setup_accept(
               &setup_adapter, 77, 71, 1000) ==
           CL_HONDA_SETUP_TRANSPORT_OK);
    accepted_fd = cl_honda_setup_transport_borrow_fd(
        &setup_adapter.transport, 77, 71);
    assert(accepted_fd >= 0 && setup_authority.calls == 1);
    assert(peer_admission_calls == 1 &&
           setup_adapter.peer_admission_complete == 1);
    assert(cl_native_setup_withdraw_type111(&setup_ops, 77, 71) == 0);
    assert_closed(accepted_fd);
    close(peer_fd);
    assert(setup_adapter.transport.state == CL_HONDA_SETUP_TRANSPORT_EMPTY);
    assert(factory.media_withdraw_calls == 1);
    assert(results[0].response_entry == &type110_response_token);

    /* A serialized candidate whose delivery fails remains prepared until the
     * existing generation-keyed withdrawal path closes its listener. */
    assert(cl_native_setup_dispatch_batch(
               requests, 2, &factory_fallback_token, &setup_ops, results) ==
           CL_NATIVE_SETUP_BATCH_COMPLETED);
    assert(factory.type110_calls == 2);
    assert(results[1].code == CL_NATIVE_SETUP_TYPE111_PREPARED);
    assert(cl_native_setup_finalize_type111(&results[1], 1) ==
           CL_NATIVE_SETUP_TYPE111_COMMITTED);
    listener_fd = setup_adapter.transport.listener_fd;
    assert(cl_native_setup_withdraw_type111(&setup_ops, 77, 71) == 0);
    assert_closed(listener_fd);
    assert(setup_adapter.transport.state == CL_HONDA_SETUP_TRANSPORT_EMPTY);

    /* Exercise the existing HondaSetupBridge around this adapter. Its stock
     * call is still the first operation; transport acceptance stays disabled
     * until the bridge reports delivery complete. All receiver inputs and the
     * candidate builder here are laboratory-owned mocks, not a Honda ABI. */
    memset(&bridge, 0, sizeof(bridge));
    bridge.request.stream_type = 111;
    bridge.request.parent_session = &bridge;
    bridge.request.parent_generation = 88;
    bridge.request.stream_connection = &bridge.candidate_response_token;
    bridge.request.stream_generation = 99;
    bridge.request.accepted_auxiliary_capability = &bridge.stock_response_token;
    bridge.request.opaque_request = &bridge.request;
    setup_authority.parent_generation = 88;
    setup_authority.stream_generation = 99;
    setup_authority.authorized = 1;
    setup_authority.calls = 0;
    assert(cl_honda_setup_transport_setup_adapter_init(
               &bridge_adapter, &authority_delegate, "127.0.0.1",
               authorize_mock_peer, &setup_authority, admit_mock_peer,
               &peer_admission_calls, &setup_ops) ==
           CL_HONDA_SETUP_TRANSPORT_OK);
    memset(&bridge_bindings, 0, sizeof(bridge_bindings));
    bridge_bindings.context = &bridge;
    bridge_bindings.original_setup = mock_bridge_original_setup;
    bridge_bindings.extract_type111 = mock_bridge_extract_type111;
    bridge_bindings.build_response_candidate =
        mock_bridge_build_response_candidate;
    bridge_bindings.release_response = mock_bridge_release_response;
    bridge_bindings.type111_ops = setup_ops;
    assert(cl_honda_setup_bridge_call(
               &bridge_bindings, 1, &bridge, &bridge.request,
               &bridge_result) == CL_HONDA_BRIDGE_TYPE111_PENDING);
    assert(bridge.original_calls == 1);
    assert(bridge_result.selected_response ==
           &bridge.stock_response_token);
    assert(bridge.candidate_port != 0);
    assert(cl_honda_setup_transport_setup_accept(
               &bridge_adapter, 88, 99, 0) ==
           CL_HONDA_SETUP_TRANSPORT_INVALID_STATE);
    assert(cl_honda_setup_bridge_complete(&bridge_result, 1) ==
           CL_HONDA_BRIDGE_PENDING_DELIVERY);
    assert(bridge_result.selected_response ==
           &bridge.candidate_response_token);
    assert(bridge_adapter.transport.state == CL_HONDA_SETUP_TRANSPORT_PREPARED);
    assert(cl_honda_setup_transport_setup_accept(
               &bridge_adapter, 88, 99, 0) ==
           CL_HONDA_SETUP_TRANSPORT_INVALID_STATE);
    assert(cl_honda_setup_bridge_delivery(
               &bridge_result, CL_HONDA_DELIVERY_SENT) ==
           CL_HONDA_BRIDGE_TYPE111_COMMITTED);
    assert(bridge_adapter.response_delivered == 1);
    assert(bridge.released_responses == 2);
    peer_fd = connect_loopback(bridge.candidate_port);
    assert(cl_honda_setup_transport_setup_accept(
               &bridge_adapter, 88, 99, 1000) ==
           CL_HONDA_SETUP_TRANSPORT_OK);
    accepted_fd = cl_honda_setup_transport_borrow_fd(
        &bridge_adapter.transport, 88, 99);
    assert(accepted_fd >= 0 && setup_authority.calls == 1);
    assert(cl_honda_setup_bridge_parent_ended(&bridge_result) ==
           CL_HONDA_BRIDGE_PARENT_ENDED);
    assert(factory.media_parent_withdraw_calls == 1);
    assert_closed(accepted_fd);
    close(peer_fd);
    assert(bridge_adapter.transport.state == CL_HONDA_SETUP_TRANSPORT_EMPTY);

    puts("HONDA_SETUP_TRANSPORT_PASS");
    return 0;
}
