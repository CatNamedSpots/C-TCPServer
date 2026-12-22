#include "polling.h"
#include <error.h>
#include <stdint.h>
#include <stdlib.h>
#include <sys/poll.h>

fds_table* create_table(size_t max_connections) {
    size_t size = max_connections + 1;
    size_t pollfd_size = sizeof(struct pollfd);

    if (max_connections == SIZE_MAX) {
        return NULL;
    }

    if (size >= SIZE_MAX / pollfd_size) {
        return NULL;
    }


    fds_table* data = (fds_table*) malloc(sizeof(fds_table));
    if (data == NULL) {
        return NULL;
    }

    data->size = size;
    data->table = (struct pollfd*) malloc(pollfd_size * data->size );

    if (data->table == NULL) {
        free(data);
        return NULL;
    }

    for (size_t i = 0; i < data->size; i++) {
        data->table[i] = (struct pollfd) {
            .fd = -1,
            .events = 0,
            .revents = 0
        };
    }


    return data;
}

c_tcp_server_error_t register_fd_to_fdt(fds_table* table, struct pollfd poll_fd) {
    if (poll_fd.fd < 0) {
        return tcp_server_error_create_with_message(TCP_SERVER_INVALID_FD, poll_fd.fd, "Invalid fd received in register_fd_to_fdt ");
    }

    for (size_t i = 0; i < table->size; i++) {
        if (table->table[i].fd == -1) {
            table->table[i] = poll_fd;
            return tcp_server_error_create(TCP_SERVER_OK, NO_ERROR_VALUE);
        }
    }

    return tcp_server_error_create_with_message(TCP_SERVER_NO_SPACE, NO_ERROR_VALUE, "No space in fdt when registering fd");
}

c_tcp_server_error_t delete_fd_in_fdt(fds_table* table, int fd) {
    if (fd == -1) {
        return tcp_server_error_create_with_message(TCP_SERVER_INVALID_FD, fd, "Invalid fd received in delete_fd_in_fdt ");
    }

    for (size_t i = 0; i < table->size; i++) {
        if (table->table[i].fd == fd) {
            table->table[i].fd = -1;
            return tcp_server_error_create(TCP_SERVER_OK, NO_ERROR_VALUE);
        }
    }

    return tcp_server_error_create(TCP_SERVER_NOT_FOUND, fd);
}

void destroy_table(fds_table* table) {
    free(table->table);
    free(table);
}
