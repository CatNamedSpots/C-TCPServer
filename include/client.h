#ifndef TCP_SERVER_CLIENT_H_
#define TCP_SERVER_CLIENT_H_

#define TCP_CLIENT_BUFFER_SIZE 2048

#include <netinet/in.h>

#include "error.h"

typedef enum {
    CONNECT
} TCP_SERVER_CLIENT_EVENTS;

typedef struct {
    char buffer[TCP_CLIENT_BUFFER_SIZE];
    int client_socket_fd;
    struct sockaddr_in address;
} tcp_server_client_t;

// typedef struct {
//     void (*on_client_disconnect)  (tcp_server_client_t*);
//     void (*on_client_recv_data)   (tcp_server_client_t*, uint8_t* bytes_buffer);
//     void (*on_client_connect)     (tcp_server_client_t*);
//     void (*on_client_error)       (tcp_server_client_t*);
// } tcp_server_event_functions_t;

tcp_server_client_t* tcp_server_client_create();
int tcp_server_client_get_fd(tcp_server_client_t* client);
char* tcp_server_client_get_buffer(tcp_server_client_t* client);
tcp_server_error_t tcp_server_client_destroy(tcp_server_client_t* client);


#endif
