// Test connection with the command:
// nc 127.0.0.1 8080

#include "server.h"

#include <stdio.h>
#include <stdlib.h>
#include <netinet/in.h>

int main(void) {
    tcp_server_create_response_t result =
        tcp_server_create(INADDR_LOOPBACK, 8080);

    if (result.error.error_type != TCP_SERVER_ERROR_OK) {
        fprintf(stderr, "Server creation failed: %s\n",
                result.error.message);
        return EXIT_FAILURE;
    }

    tcp_server_t *server = result.server;

    printf("Starting server on 127.0.0.1:%u\n", server->port);

    tcp_server_error_t error = tcp_server_start(server, 100);

    tcp_server_destroy(server);

    if (error.error_type != TCP_SERVER_ERROR_OK) {
        fprintf(stderr, "Server failed: %s\n", error.message);
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
