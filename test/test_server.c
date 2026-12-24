#include "server.h"
#include "unity.h"

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <unistd.h>

static int fd;
static int other_fd;
static tcp_server_create_response_t response;

static int fail_registration, fail_array, arrays_created, arrays_destroyed;

tcp_server_client_array_t *__real_tcp_server_client_array_create(size_t n);
tcp_server_client_array_t *__wrap_tcp_server_client_array_create(size_t n);
void __real_tcp_server_client_array_destroy(tcp_server_client_array_t *array);
void __wrap_tcp_server_client_array_destroy(tcp_server_client_array_t *array);

tcp_server_client_array_t *__wrap_tcp_server_client_array_create(size_t n)
{
    if (fail_array)
        return NULL;
    tcp_server_client_array_t *array = __real_tcp_server_client_array_create(n);
    if (array)
        ++arrays_created;
    return array;
}

void __wrap_tcp_server_client_array_destroy(tcp_server_client_array_t *array)
{
    if (array)
        ++arrays_destroyed;
    __real_tcp_server_client_array_destroy(array);
}

tcp_server_error_t __real_fdt_register_fd(fd_table_t *table, struct pollfd item);
tcp_server_error_t __wrap_fdt_register_fd(fd_table_t *table, struct pollfd item);

tcp_server_error_t __wrap_fdt_register_fd(fd_table_t *table, struct pollfd item)
{
    if (fail_registration) {
        fd = item.fd;
        return tcp_server_error_create(TCP_SERVER_ERROR_NO_SPACE, NO_ERROR_VALUE);
    }
    return __real_fdt_register_fd(table, item);
}

void setUp(void)
{
    response = (tcp_server_create_response_t){0};
    fd = -1;
    other_fd = -1;
    fail_registration = fail_array = arrays_created = arrays_destroyed = 0;
}

void tearDown(void)
{
    if (other_fd >= 0)
        close(other_fd);
    if (response.server)
        tcp_server_destroy(response.server);
}

static void create_successfully(uint32_t ip, uint16_t port)
{
    response = tcp_server_create(ip, port, 100);
    TEST_ASSERT_EQUAL_INT(TCP_SERVER_ERROR_OK, response.error.error_type);
    TEST_ASSERT_EQUAL_INT(NO_ERROR_VALUE, response.error.error_value);
    TEST_ASSERT_NOT_NULL(response.server);
    fd = response.server->server_socket_fd;
    TEST_ASSERT_TRUE(fd >= 0);
}

static struct sockaddr_in bound_address(int socket_fd)
{
    struct sockaddr_in address = {0};
    socklen_t size = sizeof(address);
    TEST_ASSERT_TRUE(socket_fd >= 0);
    TEST_ASSERT_EQUAL_INT(0, getsockname(socket_fd, (struct sockaddr *)&address, &size));
    TEST_ASSERT_EQUAL_UINT(sizeof(address), size);
    TEST_ASSERT_EQUAL_INT(AF_INET, address.sin_family);
    TEST_ASSERT_NOT_EQUAL(0, address.sin_port);
    return address;
}

static int socket_option(int option)
{
    int value = 0;
    socklen_t size = sizeof(value);
    TEST_ASSERT_TRUE(fd >= 0);
    TEST_ASSERT_EQUAL_INT(0, getsockopt(fd, SOL_SOCKET, option, &value, &size));
    return value;
}

static void creates_stream_socket(void)
{
    create_successfully(INADDR_LOOPBACK, 0);
    TEST_ASSERT_EQUAL_INT(SOCK_STREAM, socket_option(SO_TYPE));
}

static void enables_address_reuse(void)
{
    create_successfully(INADDR_LOOPBACK, 0);
    TEST_ASSERT_NOT_EQUAL(0, socket_option(SO_REUSEADDR));
}

static void binds_only_loopback_on_an_assigned_port(void)
{
    create_successfully(INADDR_LOOPBACK, 0);
    struct sockaddr_in address = bound_address(fd);
    TEST_ASSERT_EQUAL_UINT16(ntohs(address.sin_port), response.server->port);
    TEST_ASSERT_EQUAL_UINT16(address.sin_port, response.server->address.sin_port);
    TEST_ASSERT_EQUAL_UINT32(htonl(INADDR_LOOPBACK), address.sin_addr.s_addr);
}

static void honors_explicit_wildcard_address(void)
{
    create_successfully(INADDR_ANY, 0);
    struct sockaddr_in address = bound_address(fd);
    TEST_ASSERT_EQUAL_UINT32(htonl(INADDR_ANY), address.sin_addr.s_addr);
}

static uint16_t reserve_port(void)
{
    // Reserve a kernel-selected port independently of the function under test.
    struct sockaddr_in address = {
        .sin_family = AF_INET,
        .sin_addr.s_addr = htonl(INADDR_LOOPBACK),
    };
    other_fd = socket(AF_INET, SOCK_STREAM, 0);
    TEST_ASSERT_TRUE(other_fd >= 0);
    TEST_ASSERT_EQUAL_INT(0, bind(other_fd, (struct sockaddr *)&address, sizeof(address)));
    TEST_ASSERT_EQUAL_INT(0, listen(other_fd, 1));
    address = bound_address(other_fd);
    return ntohs(address.sin_port);
}

static void reports_occupied_port(void)
{
    uint16_t port = reserve_port();
    response = tcp_server_create(INADDR_LOOPBACK, port, 100);
    TEST_ASSERT_EQUAL_INT(TCP_SERVER_ERROR_BIND_FAILED, response.error.error_type);
    TEST_ASSERT_EQUAL_INT(EADDRINUSE, response.error.error_value);
    TEST_ASSERT_NULL(response.server);
}

static void binds_requested_port_after_release(void)
{
    uint16_t port = reserve_port();
    int status = close(other_fd);
    other_fd = -1;
    TEST_ASSERT_EQUAL_INT(0, status);

    create_successfully(INADDR_LOOPBACK, port);
    struct sockaddr_in actual = bound_address(fd);
    TEST_ASSERT_EQUAL_UINT16(port, ntohs(actual.sin_port));
    TEST_ASSERT_EQUAL_UINT16(port, response.server->port);
    TEST_ASSERT_EQUAL_UINT16(actual.sin_port, response.server->address.sin_port);
}

static void registers_nonblocking_listener(void)
{
    create_successfully(INADDR_LOOPBACK, 0);
    int flags = fcntl(fd, F_GETFL);
    TEST_ASSERT_TRUE(flags >= 0);
    TEST_ASSERT_BITS_HIGH(O_NONBLOCK, flags);
    flags = fcntl(fd, F_GETFD);
    TEST_ASSERT_TRUE(flags >= 0);
    TEST_ASSERT_BITS_HIGH(FD_CLOEXEC, flags);
    TEST_ASSERT_NOT_NULL(response.server->fdtable);
    fd_table_t *table = response.server->fdtable;
    TEST_ASSERT_NOT_NULL(table->fdtable);
    TEST_ASSERT_EQUAL_size_t(101, table->size);
    struct pollfd listener = table->fdtable[0];
    TEST_ASSERT_EQUAL_INT(0, listener.revents);
    for (size_t i = 1; i < table->size; ++i)
        TEST_ASSERT_EQUAL_INT(-1, table->fdtable[i].fd);
    TEST_ASSERT_EQUAL_INT(fd, listener.fd);
    TEST_ASSERT_BITS_HIGH(POLLIN, listener.events);
}

static void releases_socket_on_registration_failure(void)
{
    fail_registration = 1;
    response = tcp_server_create(INADDR_LOOPBACK, 0, 100);
    TEST_ASSERT_NULL(response.server);
    TEST_ASSERT_EQUAL_INT(TCP_SERVER_ERROR_FDT_REGISTER_FAILED, response.error.error_type);
    TEST_ASSERT_NOT_NULL(response.error.message);
    TEST_ASSERT_EQUAL_INT(1, arrays_destroyed);
    TEST_ASSERT_TRUE(fd >= 0);
    int status = fcntl(fd, F_GETFD);
    int saved_errno = errno;
    TEST_ASSERT_EQUAL_INT(-1, status);
    TEST_ASSERT_EQUAL_INT(EBADF, saved_errno);
}

static void exposes_storage_for_every_poll_index(void)
{
    create_successfully(INADDR_LOOPBACK, 0);
    fd_table_t *table = tcp_server_get_fd_table(response.server);
    tcp_server_client_array_t *clients = tcp_server_get_client_array(response.server);
    TEST_ASSERT_NOT_NULL(table);
    TEST_ASSERT_NOT_NULL(clients);
    TEST_ASSERT_EQUAL_PTR(response.server->fdtable, table);
    TEST_ASSERT_EQUAL_PTR(response.server->clients_array, clients);
    TEST_ASSERT_NOT_NULL(clients->array);
    // The event loop indexes clients by poll slot, including the listener offset.
    TEST_ASSERT_TRUE(clients->size >= table->size);
}

static void reports_client_array_failure(void)
{
    fail_array = 1;
    response = tcp_server_create(INADDR_LOOPBACK, 0, 100);
    TEST_ASSERT_NULL(response.server);
    TEST_ASSERT_EQUAL_INT(TCP_SERVER_ERROR_CLIENT_ARRAY_FAILED, response.error.error_type);
}

static void releases_owned_client_array(void)
{
    create_successfully(INADDR_LOOPBACK, 0);
    tcp_server_destroy(response.server);
    response.server = NULL;
    TEST_ASSERT_EQUAL_INT(1, arrays_created);
    TEST_ASSERT_EQUAL_INT(1, arrays_destroyed);
}

static void closes_owned_socket(void)
{
    create_successfully(INADDR_LOOPBACK, 0);
    tcp_server_destroy(response.server);
    response.server = NULL;
    int status = fcntl(fd, F_GETFD);
    int saved_errno = errno;
    if (status >= 0)
        close(fd);
    TEST_ASSERT_EQUAL_INT(-1, status);
    TEST_ASSERT_EQUAL_INT(EBADF, saved_errno);
}

static void tolerates_null_server(void)
{
    tcp_server_destroy(NULL);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(creates_stream_socket);
    RUN_TEST(enables_address_reuse);
    RUN_TEST(binds_only_loopback_on_an_assigned_port);
    RUN_TEST(honors_explicit_wildcard_address);
    RUN_TEST(reports_occupied_port);
    RUN_TEST(binds_requested_port_after_release);
    RUN_TEST(registers_nonblocking_listener);
    RUN_TEST(releases_socket_on_registration_failure);
    RUN_TEST(exposes_storage_for_every_poll_index);
    RUN_TEST(reports_client_array_failure);
    RUN_TEST(releases_owned_client_array);
    RUN_TEST(closes_owned_socket);
    RUN_TEST(tolerates_null_server);
    return UNITY_END();
}
