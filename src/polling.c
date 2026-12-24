

#include "polling.h"
#include <error.h>
#include <stdint.h>
#include <stdlib.h>
#include <sys/poll.h>
#include <unistd.h>
#include <stdbool.h>

// already reserves space for the server fd (max_connections + 1)
fd_table_t* fdt_table_create(size_t max_connections) {
    size_t size = max_connections + 1;
    size_t pollfd_size = sizeof(struct pollfd);

    if (max_connections == SIZE_MAX) {
        return NULL;
    }

    if (size >= SIZE_MAX / pollfd_size) {
        return NULL;
    }


    fd_table_t* data = (fd_table_t*) malloc(sizeof(fd_table_t));
    if (data == NULL) {
        return NULL;
    }

    data->size = size;
    data->fdtable = (struct pollfd*) malloc(pollfd_size * data->size );

    if (data->fdtable == NULL) {
        free(data);
        return NULL;
    }

    for (size_t i = 0; i < data->size; i++) {
        data->fdtable[i] = (struct pollfd) {
            .fd = -1,
            .events = 0,
            .revents = 0
        };
    }


    return data;
}

tcp_server_error_t fdt_register_fd(fd_table_t* table, struct pollfd poll_fd) {
    if (poll_fd.fd < 0) {
        return tcp_server_error_create_with_message(TCP_SERVER_ERROR_INVALID_FD, poll_fd.fd, "Invalid fd received in fdt_register_fd ");
    }

    for (size_t i = 0; i < table->size; i++) {
        if (table->fdtable[i].fd == -1) {
            table->fdtable[i] = poll_fd;
            return tcp_server_error_create(TCP_SERVER_ERROR_OK, NO_ERROR_VALUE);
        }
    }

    return tcp_server_error_create_with_message(TCP_SERVER_ERROR_NO_SPACE, NO_ERROR_VALUE, "No space in fdt when registering fd");
}

tcp_server_error_t fdt_delete_fd(fd_table_t* table, int fd) {
    if (fd == -1) {
        return tcp_server_error_create_with_message(TCP_SERVER_ERROR_INVALID_FD, fd, "Invalid fd received in fdt_delete_fd ");
    }

    for (size_t i = 0; i < table->size; i++) {
        if (table->fdtable[i].fd == fd) {
            table->fdtable[i].fd = -1;
            return tcp_server_error_create(TCP_SERVER_ERROR_OK, NO_ERROR_VALUE);
        }
    }

    return tcp_server_error_create(TCP_SERVER_ERROR_NOT_FOUND, fd);
}

bool fdt_has_space(fd_table_t* table) {
    for (size_t i = 0; i < table->size; i++) {
        if (table->fdtable[i].fd == -1) {
            return true;
        }
    }

    return false;
}

void fdt_close_all_fds(fd_table_t* table) {
    for (size_t i = 0; i < table->size; i++) {
        struct pollfd item = table->fdtable[i];

        if (item.fd == -1) continue;

        close(item.fd);
    }
}

void fdt_destroy(fd_table_t* table) {
    free(table->fdtable);
    free(table);
}
