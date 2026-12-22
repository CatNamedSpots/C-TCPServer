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
    if (response.server)
        close_server(response.server);
}

static void create_successfully(const char *ip, uint16_t port)
{
    response = create_tcp_server(ip, port);
    TEST_ASSERT_EQUAL_INT(TCP_SERVER_OK, response.error.error_type);
    TEST_ASSERT_EQUAL_INT(NO_ERROR_VALUE, response.error.error_value);
    TEST_ASSERT_NOT_NULL(response.server);
    fd = response.server->socket_fd;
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
    create_successfully("127.0.0.1", 0);
    TEST_ASSERT_EQUAL_INT(SOCK_STREAM, socket_option(SO_TYPE));
}

static void enables_address_reuse(void)
{
    create_successfully("127.0.0.1", 0);
    TEST_ASSERT_NOT_EQUAL(0, socket_option(SO_REUSEADDR));
}

static void binds_only_loopback_on_an_assigned_port(void)
{
    create_successfully("127.0.0.1", 0);
    struct sockaddr_in address = bound_address(fd);
    TEST_ASSERT_EQUAL_UINT32(htonl(INADDR_LOOPBACK), address.sin_addr.s_addr);
}

static void honors_explicit_wildcard_address(void)
{
    create_successfully("0.0.0.0", 0);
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
    response = create_tcp_server("127.0.0.1", port);
    TEST_ASSERT_EQUAL_INT(TCP_SERVER_BIND_FAILED, response.error.error_type);
    TEST_ASSERT_EQUAL_INT(EADDRINUSE, response.error.error_value);
    TEST_ASSERT_NULL(response.server);
}

static void binds_requested_port_after_release(void)
{
    uint16_t port = reserve_port();
    int status = close(other_fd);
    other_fd = -1;
    TEST_ASSERT_EQUAL_INT(0, status);

    create_successfully("127.0.0.1", port);
    struct sockaddr_in actual = bound_address(fd);
    TEST_ASSERT_EQUAL_UINT16(port, ntohs(actual.sin_port));
    TEST_ASSERT_EQUAL_UINT16(port, response.server->port);
    TEST_ASSERT_EQUAL_UINT16(actual.sin_port, response.server->address.sin_port);
}

static void expect_invalid_address(const char *ip)
{
    response = create_tcp_server(ip, 0);
    TEST_ASSERT_EQUAL_INT(TCP_SERVER_INET_PTON_FAILED, response.error.error_type);
    TEST_ASSERT_NULL(response.server);
}

static void rejects_empty_address(void)
{
    expect_invalid_address("");
}

static void rejects_invalid_octet(void)
{
    expect_invalid_address("127.0.0.256");
}

static void rejects_ipv6_address(void)
{
    expect_invalid_address("::1");
}

static void closes_owned_socket(void)
{
    // Independent fixture so address parsing failures cannot mask cleanup bugs.
    response.server = calloc(1, sizeof(*response.server));
    TEST_ASSERT_NOT_NULL(response.server);
    fd = response.server->socket_fd = socket(AF_INET, SOCK_STREAM, 0);
    TEST_ASSERT_TRUE(fd >= 0);
    close_server(response.server);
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
    close_server(NULL);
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
    RUN_TEST(rejects_empty_address);
    RUN_TEST(rejects_invalid_octet);
    RUN_TEST(rejects_ipv6_address);
    RUN_TEST(closes_owned_socket);
    RUN_TEST(tolerates_null_server);
    return UNITY_END();
}
