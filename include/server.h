#ifndef TCP_SERVER_H_
#define TCP_SERVER_H_

#include "client.h"
#include "error.h"
#include "polling.h"
#include <stdint.h>

#include <poll.h>
#include <sys/socket.h>
#include <netinet/in.h>



typedef struct {
    int  server_socket_fd;
    uint16_t port;
    struct sockaddr_in address;
    int max_connections;

    fd_table_t* fdtable;
    tcp_server_client_array_t* clients_array;
} tcp_server_t;



typedef struct {
    tcp_server_t* server;
    tcp_server_error_t error;
} tcp_server_create_response_t;

typedef struct {
    tcp_server_client_t client;
    tcp_server_error_t error;
} tcp_server_accept_client_response_t;

// IPv4 address and port are in host byte order. Port zero requests an assigned port.
// On success, release the server with tcp_server_destroy(). On failure, server is NULL.
tcp_server_create_response_t tcp_server_create(uint32_t server_ip, uint16_t port, int max_connections);
tcp_server_error_t tcp_server_start(tcp_server_t* server);
void tcp_server_destroy(tcp_server_t* server);

tcp_server_client_array_t* tcp_server_get_client_array(tcp_server_t* server);
fd_table_t* tcp_server_get_fd_table(tcp_server_t* server);




#endif
