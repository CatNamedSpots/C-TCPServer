#ifndef C_TCP_POLLING_H_
#define C_TCP_POLLING_H_

#include "error.h"
#include <stddef.h>
#include <poll.h>

typedef struct {
    size_t size;
    struct pollfd* table;
} fds_table;

fds_table* create_table(size_t max_connections);
c_tcp_server_error_t register_fd_to_fdt(fds_table* table, struct pollfd poll_fd);
c_tcp_server_error_t delete_fd_in_fdt(fds_table* table, int fd);
void destroy_table(fds_table* table);

#endif
