#ifndef TCP_SERVER_POLLING_H_
#define TCP_SERVER_POLLING_H_

#include "error.h"
#include <stddef.h>
#include <poll.h>

#include <stdbool.h>

typedef struct {
    size_t size;
    struct pollfd* fdtable;
} fd_table_t;

fd_table_t* fdt_table_create(size_t max_connections);
tcp_server_error_t fdt_register_fd(fd_table_t* table, struct pollfd poll_fd);
tcp_server_error_t fdt_delete_fd(fd_table_t* table, int fd);
void fdt_close_all_fds(fd_table_t* table);
void fdt_destroy(fd_table_t* table);
bool fdt_has_space(fd_table_t* table);

#endif
