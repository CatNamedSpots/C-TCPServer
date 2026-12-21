#include "server.h"
#include "error.h"
#include <stdlib.h>
#include <errno.h>
#include <unistd.h>



tcp_server_create_response_t return_tcp_server_create_response(tcp_server* server_fd, c_tcp_server_error_enum_t error_type, int error_value) {
    return (tcp_server_create_response_t) {
        .error = tcp_server_error_create(error_type, error_value),
        .server = server_fd
    };
}

// create socket, return server object
tcp_server_create_response_t create_tcp_server(uint32_t server_ip, uint16_t port) {
    tcp_server* server = (tcp_server*) malloc(sizeof(tcp_server));

    if (server == NULL) {
        return return_tcp_server_create_response(server, TCP_SERVER_MALLOC_FAILED, NO_ERROR_VALUE);
    }

    server->address.sin_addr.s_addr = htonl(server_ip);
    server->address.sin_port = htons(port);
    server->address.sin_family = AF_INET;

    int opt = 1;
    int status;

    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd <= -1) {
        int saved_errno = errno;
        close(server_fd);
        return return_tcp_server_create_response(server, TCP_SERVER_SOCKET_FAILED, errno);
    }

    status = setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR | SO_REUSEADDR, &opt, sizeof(opt));
    if (status <= -1) {
        int saved_errno = errno;
        close(server_fd);
        return return_tcp_server_create_response(server, TCP_SERVER_SETSOCKOPT_FAILED, errno);
    }

    status = bind(server_fd, (struct sockaddr*) &server->address, sizeof(server->address));
    if (status <= -1) {
        int saved_errno = errno;
        close(server_fd);
        return return_tcp_server_create_response(server, TCP_SERVER_BIND_FAILED, errno);
    }

    server->socket_fd = server_fd;
    server->port = port;

    return return_tcp_server_create_response(server, TCP_SERVER_OK, NO_ERROR_VALUE);

}
