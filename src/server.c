#include <asm-generic/errno.h>
#define _GNU_SOURCE

#include <errno.h>
#include <stdlib.h>
#include <sys/poll.h>
#include <sys/socket.h>
#include <unistd.h>
#include <stdbool.h>
#include <stdio.h>

#include "server.h"
#include "client.h"
#include "error.h"
#include "polling.h"

static bool would_block(int error) {
    return error == EAGAIN || error == EWOULDBLOCK;
}

tcp_server_create_response_t tcp_server_create(uint32_t server_ip, uint16_t port, int max_connections) {
    tcp_server_create_response_t result = {0};
    if (max_connections <= 0) {
        result.error = tcp_server_error_create_with_message(
            TCP_SERVER_ERROR_MAX_CONNECTIONS_INVALID,
            NO_ERROR_VALUE,
            "Invalid number of max connections. Must be >0"
        );

        return result;
    }

    tcp_server_t* server = calloc(1, sizeof(tcp_server_t));
    if (server == NULL) {
        result.error = tcp_server_error_create(TCP_SERVER_ERROR_MALLOC_FAILED, errno);
        return result;
    }

    server->max_connections = max_connections;
    server->address = (struct sockaddr_in) {
        .sin_family = AF_INET,
        .sin_addr.s_addr = htonl(server_ip),
        .sin_port = htons(port)
    };

    int fd = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    if (fd == -1) {
        result.error = tcp_server_error_create(TCP_SERVER_ERROR_SOCKET_FAILED, errno);
        goto fail;
    }

    server->server_socket_fd = fd;

    int reuse = 1;
    if (setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) == -1) {
        result.error = tcp_server_error_create(TCP_SERVER_ERROR_SETSOCKOPT_FAILED, errno);
        goto fail;
    }

    if (bind(fd, (struct sockaddr*)&server->address, sizeof(server->address)) == -1) {
        result.error = tcp_server_error_create(TCP_SERVER_ERROR_BIND_FAILED, errno);
        goto fail;
    }

    if (port == 0) {
        socklen_t len = sizeof(server->address);
        if (getsockname(fd, (struct sockaddr*)&server->address, &len) == -1) {
            result.error = tcp_server_error_create(TCP_SERVER_ERROR_GETSOCKNAME_FAILED, errno);
            goto fail;
        }
    }
    server->port = ntohs(server->address.sin_port);

    server->fdtable = fdt_table_create(max_connections);
    if (server->fdtable == NULL) {
        result.error = tcp_server_error_create(TCP_SERVER_ERROR_FDT_CREATE_FAILED, errno);
        goto fail;
    }

    server->clients_array = tcp_server_client_array_create(server->fdtable->size);
    if (server->clients_array == NULL) {
        result.error = tcp_server_error_create(TCP_SERVER_ERROR_CLIENT_ARRAY_FAILED, NO_ERROR_VALUE);
        goto fail;
    }

    tcp_server_error_t registration = fdt_register_fd(server->fdtable, (struct pollfd) {
        .fd = fd,
        .events = POLLIN
    });
    if (registration.error_type != TCP_SERVER_ERROR_OK) {
        result.error = tcp_server_error_create(TCP_SERVER_ERROR_FDT_REGISTER_FAILED,
                                               registration.error_value);
        goto fail;
    }

    result.server = server;
    result.error = tcp_server_error_create(TCP_SERVER_ERROR_OK, NO_ERROR_VALUE);
    return result;

fail:
    if (server->fdtable != NULL)
        fdt_destroy(server->fdtable);
    if (fd >= 0)
        close(fd);

    if (server->clients_array != NULL) {
        tcp_server_client_array_destroy(server->clients_array);
    }

    free(server);
    return result;
}

void tcp_server_destroy(tcp_server_t* server) {
    if (server == NULL)
        return;

    if (server->fdtable != NULL) {
        fdt_close_all_fds(server->fdtable);
        fdt_destroy(server->fdtable);
    }

    tcp_server_client_array_destroy(server->clients_array);

    free(server);
}

void disconnect_client(tcp_server_t* server, int index) {
    struct pollfd* item = &server->fdtable->fdtable[index];
    int fd = item->fd;

    if (fd < 0) return;

    fdt_delete_fd(server->fdtable, fd);
    server->clients_array->array[index] = (tcp_server_client_t) {0};

    if (close(fd) == -1) {
        perror("close");
    }
}

void handle_write(tcp_server_t* server, int index) {
    struct pollfd* item = &server->fdtable->fdtable[index];
    tcp_server_client_t* client = &server->clients_array->array[index];

    size_t remaining = client->length - client->write_offset;

    ssize_t bytes = send(item->fd, client->buffer + client->write_offset, remaining, MSG_NOSIGNAL);

    if (bytes == -1) {
        if (errno == EINTR || would_block(errno))
            return;

        perror("send");
        disconnect_client(server, index);
        return;
    }

    if (bytes == 0) {
        disconnect_client(server, index);
        return;
    }

    client->write_offset += (size_t) bytes;

    if (client->write_offset == client->length) {
        client->length = 0;
        client->write_offset = 0;

        item->events = POLLIN;
    }

}

void handle_read(tcp_server_t* server, int index) {
    struct pollfd       *item = &server->fdtable->fdtable[index];
    tcp_server_client_t *client = &server->clients_array->array[index];

    ssize_t bytes = recv(item->fd, client->buffer, sizeof(client->buffer), 0);

    if (bytes == -1) {
        if (errno == EINTR || would_block(errno)) {
            return;
        }

        disconnect_client(server, index);
        return;
    }

    if (bytes == 0) {
        disconnect_client(server, index);
        return;
    }

    client->length = (size_t) bytes;
    client->write_offset = 0;

    item->events = POLLOUT;
}




void handle_client(tcp_server_t* server, int index) {
    if (index >= server->fdtable->size) {
        return;
    }

    struct pollfd item = server->fdtable->fdtable[index];
    tcp_server_client_t* client = &server->clients_array->array[index];
    short events = item.revents;

    if (events & POLLNVAL) {
        // Remove invalid entry without closing an invalid fd
        fdt_delete_fd(server->fdtable, item.fd);
        *client = (tcp_server_client_t) {0};
        return;
    }

    if (events & POLLERR) {
        // Optionally retrieve SO_ERROR for diagnostics.
        disconnect_client(server, index);
        return;
    }

    if (client->write_offset < client->length) {
        if (events & POLLOUT) {
            handle_write(server, index);
        } else if (events & POLLHUP) {
            disconnect_client(server, index);
        }

        return;
    }

    if (events & (POLLIN | POLLHUP)) {
        handle_read(server, index);
    }
}


tcp_server_accept_client_response_t handle_accept_client(tcp_server_t* server) {
    tcp_server_accept_client_response_t response = {0};
    tcp_server_client_t client_data = {0};

    socklen_t addrlen = sizeof(struct sockaddr_in);

    int client_fd = accept4(server->server_socket_fd, (struct sockaddr*) &client_data.address, &addrlen, SOCK_NONBLOCK | SOCK_CLOEXEC);
    if (client_fd < 0) {
        response.error = tcp_server_error_create(TCP_SERVER_ERROR_ACCEPT_FAILED, errno);
        return response;
    }

    tcp_server_error_t registration = fdt_register_fd(server->fdtable, (struct pollfd) {
        .fd = client_fd,
        .events = POLLIN
    });


    if (registration.error_type != TCP_SERVER_ERROR_OK) {
        close(client_fd);
        response.error = registration;
        return response;
    }

    // TODO: make fdt_register_fd return the index so this loop
    // becomes unnecessary
    for (size_t i = 0; i < server->fdtable->size; ++i) {
        if (server->fdtable->fdtable[i].fd == client_fd) {
            server->clients_array->array[i] = client_data;
            break;
        }
    }


    response.client = client_data;
    response.error = tcp_server_error_create(TCP_SERVER_ERROR_OK, NO_ERROR_VALUE);
    return response;
}

tcp_server_error_t handle_events(tcp_server_t* server) {
    for (size_t i = 0; i < server->fdtable->size; i++) {
        struct pollfd *item = &server->fdtable->fdtable[i];

        if (item->fd == -1 || item->revents == 0) {
            continue;
        }


        if (item->fd == server->server_socket_fd) {
            // invalid descriptor
            if (item->revents & POLLNVAL) {
                fdt_delete_fd(server->fdtable, item->fd);
                server->server_socket_fd = -1;

                return tcp_server_error_create_with_message(
                    TCP_SERVER_ERROR_INVALID_FD,
                    NO_ERROR_VALUE,
                    "A fatal error has occured in handle_events(). Server socket POLLNVAL received"
                );
            }

            if (item->revents & POLLERR) {
                int error = 0;
                socklen_t len = sizeof(error);

                int status = getsockopt(item->fd, SOL_SOCKET, SO_ERROR, &error, &len);
                if (status == -1) {
                    return tcp_server_error_create(TCP_SERVER_ERROR_GETSOCKOPT_FAILED, errno);
                }

                return tcp_server_error_create_with_message(
                    TCP_SERVER_ERROR_SOCKET_FAILED,
                    error,
                    "A fatal error has occured in handle_events(). Server socket POLLERR received"
                );
            }

            if (item->revents & POLLHUP) {
                return tcp_server_error_create_with_message(
                    TCP_SERVER_ERROR_SOCKET_FAILED,
                    NO_ERROR_VALUE,
                    "Listening socket reported an unexpected hangup"
                );
            }

            if (item->revents & POLLIN) {
                if (!space_available) {
                    item->events = 0;
                    continue;
                }

                tcp_server_accept_client_response_t response = handle_accept_client(server);
                if (response.error.error_type != TCP_SERVER_ERROR_OK) {
                    int err = response.error.error_value;

                    if (response.error.error_type == TCP_SERVER_ERROR_ACCEPT_FAILED &&
                        (err == EINTR || would_block(err) || err == ECONNABORTED)) {
                        continue;
                    }

                    return response.error;
                }
            }




            continue;
        }

        handle_client(server, i);
    }

    return tcp_server_error_create(TCP_SERVER_ERROR_OK, NO_ERROR_VALUE);
}

tcp_server_error_t tcp_server_start(tcp_server_t* server) {
    int status = listen(server->server_socket_fd, server->max_connections);

    if (status < 0) {
        return tcp_server_error_create(TCP_SERVER_ERROR_LISTEN_FAILED, errno);
    }

    bool serverEventLoop = true;
    socklen_t addrlen = sizeof(struct sockaddr_in);

    while (serverEventLoop) {
        tcp_server_client_t client_data = {0};
        struct pollfd *server_listener = &server->fdtable->fdtable[0];

        server_listener->events = fdt_has_space(server->fdtable)
            ? POLLIN
            : 0;

        status = poll(server->fdtable->fdtable, server->fdtable->size, -1);
        if (status < 0) {
            if (errno == EINTR) {
                continue;
            }

            return tcp_server_error_create_with_message(TCP_SERVER_ERROR_POLL_FAILED, errno, "Polling failed in tcp_server_start");
        }

        tcp_server_error_t events_return = handle_events(server);
        if (events_return.error_type != TCP_SERVER_ERROR_OK) {
            return events_return;
        }
    }

    return tcp_server_error_create(TCP_SERVER_ERROR_OK, NO_ERROR_VALUE);
}

tcp_server_client_array_t* tcp_server_get_client_array(tcp_server_t* server) {
    return server->clients_array;
}

fd_table_t* tcp_server_get_fd_table(tcp_server_t* server) {
    return server->fdtable;
}
