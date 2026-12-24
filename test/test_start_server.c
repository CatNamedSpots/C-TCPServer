#define _GNU_SOURCE
#include "server.h"
#include "unity.h"

#include <errno.h>
#include <fcntl.h>
#include <time.h>
#include <unistd.h>

enum { MAX_CONNECTIONS = 3 };
static tcp_server_t *server;
static int peers[MAX_CONNECTIONS];
static short listener_fault;
static int listen_error, listen_calls, poll_calls, connections;

int __real_listen(int fd, int backlog);
int __wrap_listen(int fd, int backlog);

void setUp(void)
{
    listener_fault = 0;
    listen_error = listen_calls = poll_calls = connections = 0;
    for (int i = 0; i < MAX_CONNECTIONS; ++i)
        peers[i] = -1;
    tcp_server_create_response_t result = tcp_server_create(INADDR_LOOPBACK, 0, MAX_CONNECTIONS);
    server = result.server;
    TEST_ASSERT_EQUAL_INT(TCP_SERVER_ERROR_OK, result.error.error_type);
    TEST_ASSERT_NOT_NULL(server);
}

void tearDown(void)
{
    for (int i = 0; i < MAX_CONNECTIONS; ++i)
        if (peers[i] >= 0)
            close(peers[i]);
    tcp_server_destroy(server);
    server = NULL;
}

int __wrap_listen(int fd, int backlog)
{
    ++listen_calls;
    TEST_ASSERT_EQUAL_INT(server->server_socket_fd, fd);
    TEST_ASSERT_EQUAL_INT(MAX_CONNECTIONS, backlog);
    if (listen_error) {
        errno = listen_error;
        return -1;
    }
    return __real_listen(fd, backlog);
}

// Interpose only in this executable. Queue one real connection per iteration,
// then stop the unbounded event loop with a deterministic poll failure.
int __wrap_poll(struct pollfd *fds, nfds_t count, int timeout);
int __wrap_poll(struct pollfd *fds, nfds_t count, int timeout)
{
    TEST_ASSERT_EQUAL_INT(1, listen_calls);
    TEST_ASSERT_EQUAL_PTR(server->fdtable->fdtable, fds);
    TEST_ASSERT_TRUE(count == server->fdtable->size);
    TEST_ASSERT_EQUAL_INT(-1, timeout);
    int index = poll_calls++;
    if (index == 0 && listener_fault) {
        fds[0].revents = listener_fault;
        return 1;
    }
    if (index >= connections) {
        errno = EIO;
        return -1;
    }

    peers[index] = socket(AF_INET, SOCK_STREAM, 0);
    TEST_ASSERT_TRUE(peers[index] >= 0);
    TEST_ASSERT_EQUAL_INT(0, connect(peers[index], (struct sockaddr *)&server->address,
                                     sizeof(server->address)));
    const struct timespec limit = {.tv_sec = 1};
    int ready = ppoll(fds, count, &limit, NULL);
    TEST_ASSERT_TRUE(ready > 0);
    TEST_ASSERT_BITS_HIGH(POLLIN, fds[0].revents);
    return ready;
}

static void listen_failure_stops_before_poll(void)
{
    listen_error = EADDRINUSE;
    tcp_server_error_t result = tcp_server_start(server);
    TEST_ASSERT_EQUAL_INT(TCP_SERVER_ERROR_LISTEN_FAILED, result.error_type);
    TEST_ASSERT_EQUAL_INT(listen_error, result.error_value);
    TEST_ASSERT_EQUAL_INT(1, listen_calls);
    TEST_ASSERT_EQUAL_INT(0, poll_calls);
    TEST_ASSERT_TRUE(fcntl(server->server_socket_fd, F_GETFD) >= 0);
}

static void run_until_poll_failure(int clients)
{
    connections = clients;
    tcp_server_error_t result = tcp_server_start(server);
    TEST_ASSERT_EQUAL_INT(TCP_SERVER_ERROR_POLL_FAILED, result.error_type);
    TEST_ASSERT_EQUAL_INT(EIO, result.error_value);
    TEST_ASSERT_EQUAL_INT(clients + 1, poll_calls);
    TEST_ASSERT_EQUAL_INT(server->server_socket_fd, server->fdtable->fdtable[0].fd);
}

static void poll_failure_preserves_listener(void)
{
    run_until_poll_failure(0);
    int listening = 0;
    socklen_t len = sizeof(listening);
    TEST_ASSERT_EQUAL_INT(0, getsockopt(server->server_socket_fd, SOL_SOCKET,
                                        SO_ACCEPTCONN, &listening, &len));
    TEST_ASSERT_TRUE(listening);
}

static void registers_each_peer_once_and_closes_clients_on_destroy(void)
{
    struct sockaddr_in local = server->address;
    run_until_poll_failure(MAX_CONNECTIONS);
    TEST_ASSERT_EQUAL_UINT16(local.sin_port, server->address.sin_port);
    TEST_ASSERT_EQUAL_UINT32(local.sin_addr.s_addr, server->address.sin_addr.s_addr);
    TEST_ASSERT_EQUAL_size_t(MAX_CONNECTIONS + 1, server->fdtable->size);
    int accepted[MAX_CONNECTIONS];
    for (int i = 0; i < MAX_CONNECTIONS; ++i) {
        struct pollfd item = server->fdtable->fdtable[i + 1];
        accepted[i] = item.fd;
        TEST_ASSERT_BITS_HIGH(POLLIN, item.events);
        int flags = fcntl(item.fd, F_GETFL);
        TEST_ASSERT_TRUE(flags >= 0);
        TEST_ASSERT_BITS_HIGH(O_NONBLOCK, flags);
        flags = fcntl(item.fd, F_GETFD);
        TEST_ASSERT_TRUE(flags >= 0);
        TEST_ASSERT_BITS_HIGH(FD_CLOEXEC, flags);

        struct sockaddr_in expected = {0}, actual = {0};
        socklen_t len = sizeof(expected);
        TEST_ASSERT_EQUAL_INT(0, getsockname(peers[i], (struct sockaddr *)&expected, &len));
        len = sizeof(actual);
        TEST_ASSERT_EQUAL_INT(0, getpeername(item.fd, (struct sockaddr *)&actual, &len));
        TEST_ASSERT_EQUAL_UINT16(expected.sin_port, actual.sin_port);
        TEST_ASSERT_EQUAL_UINT32(expected.sin_addr.s_addr, actual.sin_addr.s_addr);
    }
    for (size_t i = MAX_CONNECTIONS + 1; i < server->fdtable->size; ++i)
        TEST_ASSERT_EQUAL_INT(-1, server->fdtable->fdtable[i].fd);

    tcp_server_destroy(server);
    server = NULL;
    for (int i = 0; i < MAX_CONNECTIONS; ++i) {
        int status = fcntl(accepted[i], F_GETFD);
        int error = errno;
        TEST_ASSERT_EQUAL_INT(-1, status);
        TEST_ASSERT_EQUAL_INT(EBADF, error);
    }
}

static void stores_peer_in_matching_client_slot(void)
{
    run_until_poll_failure(1);
    tcp_server_client_array_t *clients = tcp_server_get_client_array(server);
    TEST_ASSERT_NOT_NULL(clients);
    TEST_ASSERT_NOT_NULL(clients->array);
    TEST_ASSERT_TRUE(clients->size > 1);
    struct sockaddr_in peer = {0};
    socklen_t len = sizeof(peer);
    TEST_ASSERT_EQUAL_INT(0, getsockname(peers[0], (struct sockaddr *)&peer, &len));
    tcp_server_client_t *client = &clients->array[1];
    TEST_ASSERT_EQUAL_INT(AF_INET, client->address.sin_family);
    TEST_ASSERT_EQUAL_UINT16(peer.sin_port, client->address.sin_port);
    TEST_ASSERT_EQUAL_UINT32(peer.sin_addr.s_addr, client->address.sin_addr.s_addr);
    TEST_ASSERT_EQUAL_size_t(0, client->length);
    TEST_ASSERT_EQUAL_size_t(0, client->write_offset);
}

static void listener_error_without_readiness_is_fatal(void)
{
    listener_fault = POLLERR;
    tcp_server_error_t result = tcp_server_start(server);
    TEST_ASSERT_EQUAL_INT(TCP_SERVER_ERROR_SOCKET_FAILED, result.error_type);
    TEST_ASSERT_EQUAL_INT(1, poll_calls);
}

static void listener_hangup_without_readiness_is_fatal(void)
{
    listener_fault = POLLHUP;
    tcp_server_error_t result = tcp_server_start(server);
    TEST_ASSERT_EQUAL_INT(TCP_SERVER_ERROR_SOCKET_FAILED, result.error_type);
    TEST_ASSERT_EQUAL_INT(1, poll_calls);
}

static void invalid_listener_is_forgotten_before_destroy(void)
{
    // Keep the real fd open as a stand-in for a reused descriptor.
    int fd = server->server_socket_fd;
    listener_fault = POLLNVAL;
    tcp_server_error_t result = tcp_server_start(server);
    TEST_ASSERT_EQUAL_INT(TCP_SERVER_ERROR_INVALID_FD, result.error_type);
    TEST_ASSERT_EQUAL_INT(-1, server->server_socket_fd);
    TEST_ASSERT_EQUAL_INT(-1, server->fdtable->fdtable[0].fd);
    tcp_server_destroy(server);
    server = NULL;
    TEST_ASSERT_EQUAL_INT(0, close(fd));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(listener_error_without_readiness_is_fatal);
    RUN_TEST(listener_hangup_without_readiness_is_fatal);
    RUN_TEST(invalid_listener_is_forgotten_before_destroy);
    RUN_TEST(listen_failure_stops_before_poll);
    RUN_TEST(poll_failure_preserves_listener);
    RUN_TEST(stores_peer_in_matching_client_slot);
    RUN_TEST(registers_each_peer_once_and_closes_clients_on_destroy);
    return UNITY_END();
}
