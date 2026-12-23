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
    fd_table_t fdtable;
} tcp_server_t;


typedef struct {
    tcp_server_t* server;
    tcp_server_error_t error;
} tcp_server_create_response_t;

tcp_server_create_response_t tcp_server_create(uint32_t server_ip, uint16_t port);
tcp_server_error_t tcp_server_start();
void tcp_server_destroy(tcp_server_t* server);
tcp_server_error_t tcp_server_send_bytes_to_client(tcp_server_t* server, tcp_server_client_t* client);
tcp_server_error_t tcp_server_read_bytes_from_client(tcp_server_t* server, tcp_server_client_t* client);


#endif
