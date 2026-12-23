#ifndef TCP_SERVER_CLIENT_H_
#define TCP_SERVER_CLIENT_H_

#define TCP_CLIENT_BUFFER_SIZE 4096

#include <netinet/in.h>

#include "error.h"
#include "polling.h"

typedef enum {
    CONNECT
} TCP_SERVER_CLIENT_EVENTS;

typedef struct {
    uint8_t buffer[TCP_CLIENT_BUFFER_SIZE];
    size_t length; // number of bytes in buffer
    size_t write_offset; // number of bytes sent
    struct sockaddr_in address;
} tcp_server_client_t;

typedef struct {
    tcp_server_client_t* array;
    size_t size;
} tcp_server_client_array_t;

tcp_server_client_array_t* tcp_server_client_array_create(size_t n);
void tcp_server_client_array_destroy(tcp_server_client_array_t*);




// typedef struct {
//     void (*on_client_disconnect)  (tcp_server_client_t*);
//     void (*on_client_recv_data)   (tcp_server_client_t*, uint8_t* bytes_buffer);
//     void (*on_client_connect)     (tcp_server_client_t*);
//     void (*on_client_error)       (tcp_server_client_t*);
// } tcp_server_event_functions_t;

tcp_server_client_t* tcp_server_client_create(struct sockaddr_in address);
void tcp_server_client_destroy(tcp_server_client_t* client);



#endif
