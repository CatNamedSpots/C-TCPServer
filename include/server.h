#ifndef C_TCP_SERVER_H_
#define C_TCP_SERVER_H_

#include "error.h"
#include <stdint.h>

#include <sys/socket.h>
#include <netinet/in.h>

typedef struct {
    int socket_fd;
    uint16_t port;
    struct sockaddr_in address;
} tcp_server;

typedef struct {
    tcp_server* server;
    c_tcp_server_error_t error;
} tcp_server_create_response_t;

tcp_server_create_response_t create_tcp_server(uint32_t server_ip, uint16_t port);
c_tcp_server_error_t start_tcp_server(tcp_server* server, int n, void (*handle_client)(int));


#endif
