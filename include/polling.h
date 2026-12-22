#ifndef C_TCP_POLLING_H_
#define C_TCP_POLLING_H_

#include "error.h"
#include <stddef.h>
#include <poll.h>

typedef struct {
    size_t size;
    struct pollfd* table;
} fds_table;

fds_table* fdt_table_create(size_t max_connections);
c_tcp_server_error_t fdt_register_fd(fds_table* table, struct pollfd poll_fd);
c_tcp_server_error_t fdt_delete_fd(fds_table* table, int fd);
void fdt_destroy(fds_table* table);

#endif
