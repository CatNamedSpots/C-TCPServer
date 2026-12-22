// Wrap only this executable's socket calls. Real loopback clients are queued
// after listen succeeds, so no sleeps, fixed ports or startup races are needed.
#include "server.h"
#include "unity.h"

#include <errno.h>
#include <fcntl.h>
#include <setjmp.h>
#include <unistd.h>

int __real_listen(int fd, int backlog);
int __real_accept(int fd, struct sockaddr *peer, socklen_t *length);
int __wrap_listen(int fd, int backlog);
int __wrap_accept(int fd, struct sockaddr *peer, socklen_t *length);

enum { MAX_CLIENTS = 3 };
static tcp_server server;
static struct sockaddr_in local;
static int clients[MAX_CLIENTS];
static int accepted;
static int client_count, callbacks, listen_calls, accept_calls;
static int expected_backlog, listen_error, accept_error;
static jmp_buf completed;

void setUp(void)
{
    server = (tcp_server){.socket_fd = -1};
    for (int i = 0; i < MAX_CLIENTS; ++i)
        clients[i] = -1;
    accepted = -1;
    client_count = callbacks = listen_calls = accept_calls = 0;
    expected_backlog = 8;
    listen_error = accept_error = 0;
}

void tearDown(void)
{
    if (accepted >= 0)
        close(accepted);
    for (int i = 0; i < MAX_CLIENTS; ++i)
        if (clients[i] >= 0)
            close(clients[i]);
    if (server.socket_fd >= 0)
        close(server.socket_fd);
}

static void bind_loopback(void)
{
    local = (struct sockaddr_in){
        .sin_family = AF_INET,
        .sin_addr.s_addr = htonl(INADDR_LOOPBACK)
    };
    server.socket_fd = socket(AF_INET, SOCK_STREAM, 0);
    TEST_ASSERT_TRUE(server.socket_fd >= 0);
    TEST_ASSERT_EQUAL_INT(0, bind(server.socket_fd, (struct sockaddr *)&local, sizeof(local)));
    socklen_t length = sizeof(local);
    TEST_ASSERT_EQUAL_INT(0, getsockname(server.socket_fd, (struct sockaddr *)&local, &length));
    server.address = local;
    server.port = ntohs(local.sin_port);
}

int __wrap_listen(int fd, int backlog)
{
    ++listen_calls;
    TEST_ASSERT_EQUAL_INT(1, listen_calls);
    TEST_ASSERT_EQUAL_INT(server.socket_fd, fd);
    TEST_ASSERT_EQUAL_INT(expected_backlog, backlog);
    if (listen_error) {
        errno = listen_error;
        return -1;
    }
    int result = __real_listen(fd, backlog);
    if (result < 0)
        return result;

    for (int i = 0; i < client_count; ++i) {
        clients[i] = socket(AF_INET, SOCK_STREAM, 0);
        TEST_ASSERT_TRUE(clients[i] >= 0);
        TEST_ASSERT_EQUAL_INT(0, connect(clients[i], (struct sockaddr *)&local, sizeof(local)));
        unsigned char token = (unsigned char)(i + 1);
        TEST_ASSERT_EQUAL_INT(1, send(clients[i], &token, 1, MSG_NOSIGNAL));
        TEST_ASSERT_EQUAL_INT(0, shutdown(clients[i], SHUT_WR));
    }
    return 0;
}

int __wrap_accept(int fd, struct sockaddr *peer, socklen_t *length)
{
    TEST_ASSERT_EQUAL_INT(1, listen_calls);
    TEST_ASSERT_EQUAL_INT(server.socket_fd, fd);
    ++accept_calls;
    TEST_ASSERT_TRUE_MESSAGE(accept_calls <= client_count + 1, "Unexpected accept retry");
    if (accept_error && accept_calls == 1) {
        errno = accept_error;
        return -1;
    }
    TEST_ASSERT_TRUE_MESSAGE(accept_calls <= client_count + (accept_error != 0),
                             "No client queued for accept");
    accepted = __real_accept(fd, peer, length);
    TEST_ASSERT_TRUE(accepted >= 0);
    return accepted;
}

static void handle_client(tcp_server_client client)
{
    int fd = client.socket_fd;
    TEST_ASSERT_TRUE_MESSAGE(fd >= 0, "accept failed but the handler received a negative fd");
    TEST_ASSERT_EQUAL_INT(accepted, fd);
    TEST_ASSERT_TRUE(callbacks < client_count);
    // Check the peer against the connecting socket, including its unique port.
    struct sockaddr_in peer = {0};
    socklen_t length = sizeof(peer);
    TEST_ASSERT_EQUAL_INT(0, getsockname(clients[callbacks], (struct sockaddr *)&peer, &length));
    TEST_ASSERT_EQUAL_INT(AF_INET, client.address.sin_family);
    TEST_ASSERT_EQUAL_UINT32(peer.sin_addr.s_addr, client.address.sin_addr.s_addr);
    TEST_ASSERT_EQUAL_UINT16(peer.sin_port, client.address.sin_port);

    unsigned char token = 0;
    TEST_ASSERT_EQUAL_INT(1, recv(fd, &token, 1, 0));
    TEST_ASSERT_EQUAL_INT(callbacks + 1, token);
    TEST_ASSERT_EQUAL_INT(1, send(fd, &token, 1, MSG_NOSIGNAL));
    TEST_ASSERT_EQUAL_INT(0, close(fd));
    accepted = -1;
    ++callbacks;
    // The API has no stop operation. Leave the loop after the last callback.
    if (callbacks == client_count)
        longjmp(completed, 1);
}

static void run_clients(int count)
{
    bind_loopback();
    client_count = count;
    if (setjmp(completed) == 0) {
        (void)start_tcp_server(&server, expected_backlog, handle_client);
        TEST_FAIL_MESSAGE("Server returned before handling all clients");
    }
    TEST_ASSERT_EQUAL_INT(count, callbacks);
    for (int i = 0; i < count; ++i) {
        unsigned char reply = 0;
        TEST_ASSERT_EQUAL_INT(1, recv(clients[i], &reply, 1, 0));
        TEST_ASSERT_EQUAL_INT(i + 1, reply);
    }
}

static void expect_listen_failure(int error)
{
    c_tcp_server_error_t result = start_tcp_server(&server, expected_backlog, handle_client);
    TEST_ASSERT_EQUAL_INT(TCP_SERVER_LISTEN_FAILED, result.error_type);
    TEST_ASSERT_EQUAL_INT(error, result.error_value);
    TEST_ASSERT_EQUAL_INT(1, listen_calls);
    TEST_ASSERT_EQUAL_INT(0, accept_calls);
    TEST_ASSERT_EQUAL_INT(0, callbacks);
}

static void rejects_invalid_descriptor(void)
{
    expect_listen_failure(EBADF);
}

static void rejects_non_socket(void)
{
    server.socket_fd = open("/dev/null", O_RDONLY);
    TEST_ASSERT_TRUE(server.socket_fd >= 0);
    expect_listen_failure(ENOTSOCK);
}

static void preserves_listen_error_and_caller_socket(void)
{
    bind_loopback();
    listen_error = EADDRINUSE;
    expect_listen_failure(EADDRINUSE);
    TEST_ASSERT_TRUE(fcntl(server.socket_fd, F_GETFD) >= 0);
}

static void forwards_zero_backlog(void)
{
    expected_backlog = 0;
    run_clients(1);
}

static void exchanges_data_with_one_client(void)
{
    expected_backlog = 17;
    run_clients(1);
}

static void dispatches_three_clients_once_each(void)
{
    run_clients(MAX_CLIENTS);
    TEST_ASSERT_EQUAL_INT(MAX_CLIENTS, accept_calls);
}

static void preserves_local_endpoint_after_accept(void)
{
    run_clients(1);
    TEST_ASSERT_EQUAL_UINT16(local.sin_family, server.address.sin_family);
    TEST_ASSERT_EQUAL_UINT32(local.sin_addr.s_addr, server.address.sin_addr.s_addr);
    TEST_ASSERT_EQUAL_UINT16(local.sin_port, server.address.sin_port);
    TEST_ASSERT_EQUAL_UINT16(ntohs(local.sin_port), server.port);
}

static void retries_interrupted_accept_without_dispatching_error(void)
{
    accept_error = EINTR;
    run_clients(1);
    TEST_ASSERT_EQUAL_INT(2, accept_calls);
}

static void reports_fatal_accept_failure(void)
{
    bind_loopback();
    accept_error = EBADF;
    c_tcp_server_error_t result = start_tcp_server(&server, expected_backlog, handle_client);
    TEST_ASSERT_EQUAL_INT(TCP_SERVER_ACCEPT_FAILED, result.error_type);
    TEST_ASSERT_EQUAL_INT(EBADF, result.error_value);
    TEST_ASSERT_EQUAL_INT(1, accept_calls);
    TEST_ASSERT_EQUAL_INT(0, callbacks);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(rejects_invalid_descriptor);
    RUN_TEST(rejects_non_socket);
    RUN_TEST(preserves_listen_error_and_caller_socket);
    RUN_TEST(forwards_zero_backlog);
    RUN_TEST(exchanges_data_with_one_client);
    RUN_TEST(dispatches_three_clients_once_each);
    RUN_TEST(preserves_local_endpoint_after_accept);
    RUN_TEST(retries_interrupted_accept_without_dispatching_error);
    RUN_TEST(reports_fatal_accept_failure);
    return UNITY_END();
}
