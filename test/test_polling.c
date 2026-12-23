#include "polling.h"
#include "unity.h"

#include <errno.h>
#include <limits.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdlib.h>
#include <unistd.h>

static fd_table_t *table;
static int channel[2];
static unsigned calls, fail_at, outstanding;
static int tracking, guard_overflow, wrapped_size;

void *__real_malloc(size_t size);
void __real_free(void *ptr);
void *__wrap_malloc(size_t size);
void __wrap_free(void *ptr);

void *__wrap_malloc(size_t size)
{
    if (!tracking)
        return __real_malloc(size);
    ++calls;
    // For impossible capacities only the fixed-size header is safe to allocate.
    // Refuse the wrapped array request before the initialization loop runs.
    if (guard_overflow && (calls > 1 || size != sizeof(fd_table_t))) {
        wrapped_size = 1;
        errno = ENOMEM;
        return NULL;
    }
    if (calls == fail_at) {
        errno = ENOMEM;
        return NULL;
    }
    void *ptr = __real_malloc(size);
    if (ptr)
        ++outstanding;
    return ptr;
}

void __wrap_free(void *ptr)
{
    if (tracking && ptr)
        --outstanding;
    __real_free(ptr);
}

void setUp(void)
{
    table = NULL;
    channel[0] = channel[1] = -1;
    calls = fail_at = outstanding = 0;
    tracking = guard_overflow = wrapped_size = 0;
}

void tearDown(void)
{
    tracking = 0;
    if (table)
        fdt_destroy(table);
    for (int i = 0; i < 2; ++i)
        if (channel[i] >= 0)
            close(channel[i]);
}

static void create(size_t clients)
{
    table = fdt_table_create(clients);
    TEST_ASSERT_NOT_NULL(table);
    TEST_ASSERT_NOT_NULL(table->fdtable);
    TEST_ASSERT_TRUE(table->size == clients + 1);
}

static struct pollfd entry(int fd)
{
    return (struct pollfd){.fd = fd, .events = POLLIN | POLLPRI};
}

static void check_slot(size_t index, struct pollfd expected)
{
    struct pollfd actual = table->fdtable[index];
    TEST_ASSERT_EQUAL_INT(expected.fd, actual.fd);
    TEST_ASSERT_EQUAL_INT(expected.events, actual.events);
    TEST_ASSERT_EQUAL_INT(expected.revents, actual.revents);
}

static void add(struct pollfd item)
{
    tcp_server_error_t result = fdt_register_fd(table, item);
    TEST_ASSERT_EQUAL_INT(TCP_SERVER_ERROR_OK, result.error_type);
    TEST_ASSERT_EQUAL_INT(NO_ERROR_VALUE, result.error_value);
}

static void removes(int fd)
{
    tcp_server_error_t result = fdt_delete_fd(table, fd);
    TEST_ASSERT_EQUAL_INT(TCP_SERVER_ERROR_OK, result.error_type);
}

static void initializes_all_slots_including_listener(void)
{
    create(1024);
    for (size_t i = 0; i < table->size; ++i)
        check_slot(i, (struct pollfd){.fd = -1});
}

static void zero_clients_still_allows_listener_on_fd_zero(void)
{
    create(0);
    add(entry(0));
    check_slot(0, entry(0));
    removes(0);
    TEST_ASSERT_EQUAL_INT(-1, table->fdtable[0].fd);
}

static void full_table_preserves_every_entry(void)
{
    create(2);
    add(entry(0));
    add(entry(17));
    add(entry(INT_MAX));
    tcp_server_error_t result = fdt_register_fd(table, entry(42));
    TEST_ASSERT_EQUAL_INT(TCP_SERVER_ERROR_NO_SPACE, result.error_type);
    check_slot(0, entry(0));
    check_slot(1, entry(17));
    check_slot(2, entry(INT_MAX));
}

static void reuses_hole_without_stale_readiness(void)
{
    create(2);
    add(entry(4));
    add(entry(5));
    add(entry(6));
    table->fdtable[1].revents = POLLHUP;
    removes(5);
    struct pollfd replacement = {.fd = 9, .events = POLLOUT};
    add(replacement);
    check_slot(0, entry(4));
    check_slot(1, replacement);
    check_slot(2, entry(6));
}

static void repeated_delete_reports_missing_fd_without_mutation(void)
{
    create(1);
    add(entry(8));
    add(entry(9));
    removes(9);
    tcp_server_error_t result = fdt_delete_fd(table, 9);
    TEST_ASSERT_EQUAL_INT(TCP_SERVER_ERROR_NOT_FOUND, result.error_type);
    TEST_ASSERT_EQUAL_INT(9, result.error_value);
    check_slot(0, entry(8));
    TEST_ASSERT_EQUAL_INT(-1, table->fdtable[1].fd);
}

static void cannot_register_empty_slot_marker(void)
{
    create(1);
    tcp_server_error_t result = fdt_register_fd(table, entry(-1));
    TEST_ASSERT_EQUAL_INT(TCP_SERVER_ERROR_INVALID_FD, result.error_type);
    TEST_ASSERT_EQUAL_INT(-1, result.error_value);
    check_slot(0, (struct pollfd){.fd = -1});
}

static void cannot_delete_empty_slot_marker(void)
{
    create(1);
    tcp_server_error_t result = fdt_delete_fd(table, -1);
    TEST_ASSERT_EQUAL_INT(TCP_SERVER_ERROR_INVALID_FD, result.error_type);
    TEST_ASSERT_EQUAL_INT(-1, result.error_value);
}

static void close_all_skips_removed_descriptors(void)
{
    create(2);
    TEST_ASSERT_EQUAL_INT(0, pipe(channel));
    add(entry(channel[0]));
    add(entry(channel[1]));
    removes(channel[0]);
    fdt_close_all_fds(table);
    int status = fcntl(channel[1], F_GETFD);
    int error = errno;
    if (status < 0 && error == EBADF)
        channel[1] = -1;
    TEST_ASSERT_EQUAL_INT(-1, status);
    TEST_ASSERT_EQUAL_INT(EBADF, error);
    TEST_ASSERT_TRUE(fcntl(channel[0], F_GETFD) >= 0);
}

static void real_poll_ignores_removed_descriptor(void)
{
    create(2);
    TEST_ASSERT_EQUAL_INT(0, pipe(channel));
    add(entry(channel[0]));
    TEST_ASSERT_EQUAL_INT(0, poll(table->fdtable, table->size, 0));
    TEST_ASSERT_EQUAL_INT(1, write(channel[1], "x", 1));
    TEST_ASSERT_EQUAL_INT(1, poll(table->fdtable, table->size, 0));
    TEST_ASSERT_BITS_HIGH(POLLIN, table->fdtable[0].revents);
    removes(channel[0]);
    TEST_ASSERT_EQUAL_INT(0, poll(table->fdtable, table->size, 0));
    add(entry(channel[0]));
    TEST_ASSERT_EQUAL_INT(1, poll(table->fdtable, table->size, 0));
}

static void check_allocation_failure(unsigned attempt)
{
    fail_at = attempt;
    tracking = 1;
    table = fdt_table_create(16);
    tracking = 0;
    TEST_ASSERT_NULL(table);
    TEST_ASSERT_EQUAL_UINT(attempt, calls);
    TEST_ASSERT_EQUAL_UINT(0, outstanding);
}

static void handles_header_allocation_failure(void) { check_allocation_failure(1); }
static void releases_header_on_array_failure(void) { check_allocation_failure(2); }

static void check_overflow(size_t clients)
{
    guard_overflow = tracking = 1;
    table = fdt_table_create(clients);
    tracking = 0;
    TEST_ASSERT_NULL(table);
    TEST_ASSERT_EQUAL_UINT(0, outstanding);
    TEST_ASSERT_FALSE_MESSAGE(wrapped_size, "Capacity overflow reached malloc with a wrapped byte count");
}

static void rejects_listener_slot_overflow(void) { check_overflow(SIZE_MAX); }
static void rejects_array_byte_overflow(void) { check_overflow(SIZE_MAX / sizeof(struct pollfd)); }

static void repeated_fill_drain_and_destroy_releases_memory(void)
{
    for (int round = 0; round < 128; ++round) {
        tracking = 1;
        create(31);
        for (int fd = 0; fd < 32; ++fd)
            add(entry(fd));
        for (int fd = 31; fd >= 0; --fd)
            removes(fd);
        fdt_destroy(table);
        table = NULL;
        tracking = 0;
        TEST_ASSERT_EQUAL_UINT(0, outstanding);
    }
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(initializes_all_slots_including_listener);
    RUN_TEST(zero_clients_still_allows_listener_on_fd_zero);
    RUN_TEST(full_table_preserves_every_entry);
    RUN_TEST(reuses_hole_without_stale_readiness);
    RUN_TEST(repeated_delete_reports_missing_fd_without_mutation);
    RUN_TEST(cannot_register_empty_slot_marker);
    RUN_TEST(cannot_delete_empty_slot_marker);
    RUN_TEST(close_all_skips_removed_descriptors);
    RUN_TEST(real_poll_ignores_removed_descriptor);
    RUN_TEST(handles_header_allocation_failure);
    RUN_TEST(releases_header_on_array_failure);
    RUN_TEST(rejects_listener_slot_overflow);
    RUN_TEST(rejects_array_byte_overflow);
    RUN_TEST(repeated_fill_drain_and_destroy_releases_memory);
    return UNITY_END();
}
