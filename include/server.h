#ifndef TCP_SERVER_H_
#define TCP_SERVER_H_

#include "client.h"
#include "error.h"
#include "polling.h"
#include <stdint.h>

#include <poll.h>
#include <sys/socket.h>
#include <netinet/in.h>



// I'd prefer fdtable lifetime to be
// tied to the server. Already implemented
// now. TODO: revise this idea
typedef struct {
    int  server_socket_fd;
    uint16_t port;
    struct sockaddr_in address;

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
tcp_server_create_response_t tcp_server_create(uint32_t server_ip, uint16_t port);
tcp_server_error_t tcp_server_start(tcp_server_t* server, size_t max_clients);
void tcp_server_destroy(tcp_server_t* server);

tcp_server_client_array_t* tcp_server_get_client_array(tcp_server_t* server);
fd_table_t* tcp_server_get_fd_table(tcp_server_t* server);




#endif
