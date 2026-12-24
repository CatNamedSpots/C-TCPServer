#include "server.h"
#include "unity.h"

#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <unistd.h>

// Drive the public event loop one readiness notification at a time.
// The socket pair keeps I/O independent of the listener and array factories.
static int sockets[2];
static struct pollfd slots[2];
static tcp_server_client_t clients[2];
static fd_table_t table = {.size = 2, .fdtable = slots};
static tcp_server_client_array_t storage = {.size = 2, .array = clients};
static tcp_server_t server = {.server_socket_fd = -1, .max_connections = 1, .fdtable = &table,
                              .clients_array = &storage};
static short ready;
static size_t send_limit;
static int send_error;
static const uint8_t bytes[] = {0, 0xff, 1, 0, 2, 3, 4};

int __wrap_listen(int fd, int backlog);
int __wrap_poll(struct pollfd *fds, nfds_t count, int timeout);
ssize_t __wrap_send(int fd, const void *buf, size_t len, int flags);
ssize_t __real_send(int fd, const void *buf, size_t len, int flags);

int __wrap_listen(int fd, int backlog)
{
    (void)fd;
    (void)backlog;
    return 0;
}

int __wrap_poll(struct pollfd *fds, nfds_t count, int timeout)
{
    (void)timeout;
    TEST_ASSERT_EQUAL_PTR(slots, fds);
    TEST_ASSERT_EQUAL_size_t(2, count);
    if (!ready) {
        errno = EIO;
        return -1;
    }
    fds[1].revents = ready;
    ready = 0;
    return 1;
}

ssize_t __wrap_send(int fd, const void *buf, size_t len, int flags)
{
    if (send_error) {
        errno = send_error;
        return -1;
    }
    return __real_send(fd, buf, len > send_limit ? send_limit : len, flags);
}

void setUp(void)
{
    sockets[0] = sockets[1] = -1;
    TEST_ASSERT_EQUAL_INT(0, socketpair(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK, 0, sockets));
    slots[0] = (struct pollfd){.fd = -1};
    slots[1] = (struct pollfd){.fd = sockets[0], .events = POLLIN};
    memset(clients, 0, sizeof(clients));
    send_limit = SIZE_MAX;
    send_error = 0;
}

void tearDown(void)
{
    for (int i = 0; i < 2; ++i)
        if (sockets[i] >= 0 && fcntl(sockets[i], F_GETFD) >= 0)
            close(sockets[i]);
}

static void dispatch(short events)
{
    ready = events;
    tcp_server_error_t result = tcp_server_start(&server);
    TEST_ASSERT_EQUAL_INT(TCP_SERVER_ERROR_POLL_FAILED, result.error_type);
    TEST_ASSERT_EQUAL_INT(EIO, result.error_value);
    TEST_ASSERT_EQUAL_INT(0, ready);
}

static void queue_echo(void)
{
    TEST_ASSERT_EQUAL_INT(sizeof(bytes), write(sockets[1], bytes, sizeof(bytes)));
    dispatch(POLLIN);
    TEST_ASSERT_EQUAL_INT(POLLOUT, slots[1].events);
    TEST_ASSERT_EQUAL_size_t(sizeof(bytes), clients[1].length);
    TEST_ASSERT_EQUAL_size_t(0, clients[1].write_offset);
    TEST_ASSERT_EQUAL_MEMORY(bytes, clients[1].buffer, sizeof(bytes));
}

static void full_buffer_echo(void)
{
    uint8_t input[TCP_CLIENT_BUFFER_SIZE], output[TCP_CLIENT_BUFFER_SIZE];
    for (size_t i = 0; i < sizeof(input); ++i)
        input[i] = (uint8_t)i;
    TEST_ASSERT_EQUAL_INT(sizeof(input), write(sockets[1], input, sizeof(input)));
    dispatch(POLLIN);
    TEST_ASSERT_EQUAL_size_t(sizeof(input), clients[1].length);
    dispatch(POLLOUT);
    TEST_ASSERT_EQUAL_INT(sizeof(output), read(sockets[1], output, sizeof(output)));
    TEST_ASSERT_EQUAL_MEMORY(input, output, sizeof(input));
}

static void completed_write_resumes_reading(void)
{
    queue_echo();
    dispatch(POLLOUT);
    TEST_ASSERT_EQUAL_size_t(0, clients[1].length);
    TEST_ASSERT_EQUAL_size_t(0, clients[1].write_offset);
    TEST_ASSERT_EQUAL_INT(POLLIN, slots[1].events);
}

static void short_writes_advance_without_repeating_bytes(void)
{
    queue_echo();
    send_limit = 2;
    for (size_t sent = 2; sent < sizeof(bytes); sent += 2) {
        dispatch(POLLOUT);
        TEST_ASSERT_EQUAL_size_t(sent, clients[1].write_offset);
        TEST_ASSERT_EQUAL_INT(POLLOUT, slots[1].events);
    }
    dispatch(POLLOUT);
    uint8_t output[sizeof(bytes)];
    TEST_ASSERT_EQUAL_INT(sizeof(output), read(sockets[1], output, sizeof(output)));
    TEST_ASSERT_EQUAL_MEMORY(bytes, output, sizeof(bytes));
    TEST_ASSERT_EQUAL_size_t(0, clients[1].length);
}

static void transient_writes_preserve_pending_data(void)
{
    queue_echo();
    send_limit = 2;
    dispatch(POLLOUT);
    send_error = EINTR;
    dispatch(POLLOUT);
    send_error = EAGAIN;
    dispatch(POLLOUT);
    TEST_ASSERT_EQUAL_INT(sockets[0], slots[1].fd);
    TEST_ASSERT_EQUAL_INT(POLLOUT, slots[1].events);
    TEST_ASSERT_EQUAL_size_t(2, clients[1].write_offset);
    TEST_ASSERT_EQUAL_size_t(sizeof(bytes), clients[1].length);
    TEST_ASSERT_EQUAL_MEMORY(bytes, clients[1].buffer, sizeof(bytes));
}

static void empty_nonblocking_read_keeps_connection(void)
{
    dispatch(POLLIN);
    TEST_ASSERT_EQUAL_INT(sockets[0], slots[1].fd);
    TEST_ASSERT_EQUAL_INT(POLLIN, slots[1].events);
    TEST_ASSERT_EQUAL_size_t(0, clients[1].length);
}

static void check_disconnected(void)
{
    TEST_ASSERT_EQUAL_INT(-1, slots[1].fd);
    int status = fcntl(sockets[0], F_GETFD);
    int error = errno;
    TEST_ASSERT_EQUAL_INT(-1, status);
    TEST_ASSERT_EQUAL_INT(EBADF, error);
    TEST_ASSERT_EQUAL_size_t(0, clients[1].length);
    TEST_ASSERT_EQUAL_size_t(0, clients[1].write_offset);
}

static void eof_disconnects(void)
{
    TEST_ASSERT_EQUAL_INT(0, shutdown(sockets[1], SHUT_WR));
    dispatch(POLLIN | POLLHUP);
    check_disconnected();
}

static void fatal_write_disconnects(void)
{
    queue_echo();
    send_error = EPIPE;
    dispatch(POLLOUT);
    check_disconnected();
}

static void poll_error_discards_pending_output(void)
{
    queue_echo();
    dispatch(POLLERR | POLLOUT);
    check_disconnected();
}

static void invalid_slot_clears_client_state(void)
{
    queue_echo();
    TEST_ASSERT_EQUAL_INT(0, close(sockets[0]));
    dispatch(POLLNVAL);
    check_disconnected();
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(queue_echo);
    RUN_TEST(full_buffer_echo);
    RUN_TEST(completed_write_resumes_reading);
    RUN_TEST(short_writes_advance_without_repeating_bytes);
    RUN_TEST(transient_writes_preserve_pending_data);
    RUN_TEST(empty_nonblocking_read_keeps_connection);
    RUN_TEST(eof_disconnects);
    RUN_TEST(fatal_write_disconnects);
    RUN_TEST(poll_error_discards_pending_output);
    RUN_TEST(invalid_slot_clears_client_state);
    return UNITY_END();
}
