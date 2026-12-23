#include "server.h"
#include <string.h>
#include <error.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>

// void handle_client(tcp_server_client client) {
//     printf("Received client!\n");
//
//     const char* message = "Hello from server!\n";
//     send(client.socket_fd, message, strlen(message), 0);
//
//     close(client.socket_fd);
// }
//
// int main(void)
// {
//     const char* ip = "127.0.0.1";
//
//     tcp_server_create_response_t server = create_tcp_server(ip, 4256);
//     if (server.error.error_type != TCP_SERVER_OK) {
//         printf("\n Received error! %s %s \n", server.error.message, strerror(server.error.error_value));
//         return EXIT_FAILURE;
//     }
//
//     printf("\n\nTest\n\n");
//     start_tcp_server(server.server, 5, handle_client);
//
//     return EXIT_SUCCESS;
// }
//

int main(void) {
    return EXIT_SUCCESS;
}
