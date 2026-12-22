#include <stdlib.h>
#include <errno.h>
#include <unistd.h>
#include <stdbool.h>
#include <arpa/inet.h>

#include "server.h"
#include "error.h"
#include "polling.h"

static tcp_server_create_response_t make_server_response(tcp_server* server, c_tcp_server_error_enum_t error_type, int error_value) {
    return (tcp_server_create_response_t) {
        .error = tcp_server_error_create(error_type, error_value),
        .server = server
    };
}

// create socket, return server object
tcp_server_create_response_t create_tcp_server(const char* server_ip, uint16_t port) {
    tcp_server* server = (tcp_server*) malloc(sizeof(tcp_server));

    if (server == NULL) {
        return make_server_response(NULL, TCP_SERVER_MALLOC_FAILED, NO_ERROR_VALUE);
    }

    int status;
    int opt = 1;
    struct in_addr address;


    status = inet_pton(AF_INET, server_ip, &address);
    if (status != 1) {
        free(server);
        return make_server_response(NULL, TCP_SERVER_INET_PTON_FAILED, status);
    }

    server->address.sin_addr.s_addr = address.s_addr;
    server->address.sin_port = htons(port);
    server->address.sin_family = AF_INET;


    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd <= -1) {
        int saved_errno = errno;
        free(server);
        return make_server_response(NULL, TCP_SERVER_SOCKET_FAILED, saved_errno);
    }

    status = setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    if (status <= -1) {
        int saved_errno = errno;
        close(server_fd);
        free(server);
        return make_server_response(NULL, TCP_SERVER_SETSOCKOPT_FAILED, saved_errno);
    }

    status = bind(server_fd, (struct sockaddr*) &server->address, sizeof(server->address));
    if (status <= -1) {
        int saved_errno = errno;
        close(server_fd);
        free(server);
        return make_server_response(NULL, TCP_SERVER_BIND_FAILED, saved_errno);
    }

    server->socket_fd = server_fd;
    server->port = port;
    server->fdt = fdt_table_create(100);

    if (server->fdt == NULL) {
        close(server_fd);
        free(server);
        return make_server_response(NULL, TCP_SERVER_FDT_CREATE_FAILED, NO_ERROR_VALUE);
    }

    fdt_register_fd(server->fdt, (struct pollfd) {
        .fd = server_fd,
        .events = 0,
        .revents = 0
    });

    return make_server_response(server, TCP_SERVER_OK, NO_ERROR_VALUE);
}



// starts listening
c_tcp_server_error_t start_tcp_server(tcp_server* server, int n, void (*handle_client)(tcp_server_client)) {
    int status = listen(server->socket_fd, n);
    if (status < 0) {
        int saved_errno = errno;
        return tcp_server_error_create(TCP_SERVER_LISTEN_FAILED, errno);
    }

    bool listenLoop = true;

    socklen_t addrlen = sizeof(struct sockaddr_in);

    while (listenLoop) {
        tcp_server_client client_data;

        client_data.socket_fd = accept(server->socket_fd, (struct sockaddr*) &client_data.address, &addrlen);
        if (client_data.socket_fd < 0) {
            int saved_errno = errno;
            if (errno == EINTR) {
                continue;
            }

            return tcp_server_error_create(TCP_SERVER_ACCEPT_FAILED, errno);
        }

        handle_client(client_data);
    }

    return tcp_server_error_create(TCP_SERVER_OK, NO_ERROR_VALUE);
}


void close_server(tcp_server* server) {
    if (server == NULL) {
        return;
    }

    if (server->socket_fd >= 0) {
        close(server->socket_fd);
    }

    free(server);
}
