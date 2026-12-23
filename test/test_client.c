#include "client.h"
#include "unity.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

static tcp_server_client_array_t *clients;
static tcp_server_client_t *client;
static unsigned attempts, fail_at, live;
static int tracking;

void *__real_malloc(size_t size);
void *__real_calloc(size_t count, size_t size);
void __real_free(void *ptr);
void *__wrap_malloc(size_t size);
void *__wrap_calloc(size_t count, size_t size);
void __wrap_free(void *ptr);

static int reject_allocation(void)
{
    if (tracking && ++attempts == fail_at) {
        errno = ENOMEM;
        return 1;
    }
    return 0;
}

void *__wrap_malloc(size_t size)
{
    if (reject_allocation())
        return NULL;
    void *ptr = __real_malloc(size);
    if (tracking && ptr) {
        ++live;
        // Make missing initialization visible even on fresh heap pages.
        memset(ptr, 0xa5, size);
    }
    return ptr;
}

void *__wrap_calloc(size_t count, size_t size)
{
    if (reject_allocation())
        return NULL;
    void *ptr = __real_calloc(count, size);
    if (tracking && ptr)
        ++live;
    return ptr;
}

void __wrap_free(void *ptr)
{
    if (tracking && ptr)
        --live;
    __real_free(ptr);
}

void setUp(void)
{
    clients = NULL;
    client = NULL;
    attempts = live = fail_at = 0;
    tracking = 1;
}

void tearDown(void)
{
    tcp_server_client_destroy(client);
    tcp_server_client_array_destroy(clients);
    tracking = 0;
    TEST_ASSERT_EQUAL_UINT(0, live);
}

static void copies_peer_address(void)
{
    struct sockaddr_in peer = {.sin_family = AF_INET, .sin_port = htons(3456),
                               .sin_addr.s_addr = htonl(INADDR_LOOPBACK)};
    client = tcp_server_client_create(peer);
    TEST_ASSERT_NOT_NULL(client);
    TEST_ASSERT_EQUAL_INT(peer.sin_family, client->address.sin_family);
    TEST_ASSERT_EQUAL_UINT16(peer.sin_port, client->address.sin_port);
    TEST_ASSERT_EQUAL_UINT32(peer.sin_addr.s_addr, client->address.sin_addr.s_addr);
}

static void new_client_has_no_pending_bytes(void)
{
    client = tcp_server_client_create((struct sockaddr_in){0});
    TEST_ASSERT_NOT_NULL(client);
    TEST_ASSERT_EQUAL_size_t(0, client->length);
    TEST_ASSERT_EQUAL_size_t(0, client->write_offset);
}

static void client_allocation_failure(void)
{
    fail_at = 1;
    client = tcp_server_client_create((struct sockaddr_in){0});
    TEST_ASSERT_NULL(client);
}

static void array_slots_are_empty_and_independent(void)
{
    clients = tcp_server_client_array_create(3);
    TEST_ASSERT_NOT_NULL(clients);
    TEST_ASSERT_NOT_NULL(clients->array);
    TEST_ASSERT_EQUAL_size_t(3, clients->size);
    for (size_t i = 0; i < clients->size; ++i) {
        TEST_ASSERT_EQUAL_size_t(0, clients->array[i].length);
        TEST_ASSERT_EQUAL_size_t(0, clients->array[i].write_offset);
        clients->array[i].buffer[TCP_CLIENT_BUFFER_SIZE - 1] = (uint8_t)i;
    }
    for (size_t i = 0; i < clients->size; ++i)
        TEST_ASSERT_EQUAL_UINT8(i, clients->array[i].buffer[TCP_CLIENT_BUFFER_SIZE - 1]);
}

static void rejects_overflowing_array_size(void)
{
    clients = tcp_server_client_array_create(SIZE_MAX / sizeof(tcp_server_client_t) + 1);
    TEST_ASSERT_NULL(clients);
}

static void header_allocation_failure(void)
{
    fail_at = 1;
    clients = tcp_server_client_array_create(3);
    TEST_ASSERT_NULL(clients);
    TEST_ASSERT_EQUAL_UINT(1, attempts);
}

static void storage_allocation_failure_releases_header(void)
{
    fail_at = 2;
    clients = tcp_server_client_array_create(3);
    TEST_ASSERT_NULL(clients);
    TEST_ASSERT_EQUAL_UINT(2, attempts);
}

int main(int argc, char **argv)
{
    UNITY_BEGIN();
    if (argc == 1) {
        RUN_TEST(copies_peer_address);
        RUN_TEST(new_client_has_no_pending_bytes);
        RUN_TEST(client_allocation_failure);
        RUN_TEST(array_slots_are_empty_and_independent);
        RUN_TEST(rejects_overflowing_array_size);
    } else if (strcmp(argv[1], "header") == 0) {
        RUN_TEST(header_allocation_failure);
    } else {
        RUN_TEST(storage_allocation_failure_releases_header);
    }
    return UNITY_END();
}
