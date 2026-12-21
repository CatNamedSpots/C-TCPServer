#include "server.h"
#include "unity.h"

#include <arpa/inet.h>
#include <errno.h>
#include <stdlib.h>
#include <unistd.h>

static int fd;
static int other_fd;
static tcp_server_create_response_t response;

void setUp(void)
{
    response = (tcp_server_create_response_t){0};
    fd = -1;
    other_fd = -1;
}

void tearDown(void)
{
    if (other_fd >= 0)
        close(other_fd);
    if (fd >= 0)
        close(fd);
    free(response.server);
}

static void create_successfully(uint32_t ip, uint16_t port)
{
    response = create_tcp_server(ip, port);
    if (response.server && response.error.error_type == TCP_SERVER_OK)
        fd = response.server->socket_fd;
    TEST_ASSERT_EQUAL_INT(TCP_SERVER_OK, response.error.error_type);
    TEST_ASSERT_EQUAL_INT(NO_ERROR_VALUE, response.error.error_value);
    TEST_ASSERT_NOT_NULL(response.server);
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
    response = create_tcp_server(INADDR_LOOPBACK, port);
    if (response.server && response.error.error_type == TCP_SERVER_OK)
        fd = response.server->socket_fd;
    TEST_ASSERT_EQUAL_INT(TCP_SERVER_BIND_FAILED, response.error.error_type);
    TEST_ASSERT_EQUAL_INT(EADDRINUSE, response.error.error_value);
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

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(creates_stream_socket);
    RUN_TEST(enables_address_reuse);
    RUN_TEST(binds_only_loopback_on_an_assigned_port);
    RUN_TEST(honors_explicit_wildcard_address);
    RUN_TEST(reports_occupied_port);
    RUN_TEST(binds_requested_port_after_release);
    return UNITY_END();
}
