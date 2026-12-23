#include <stdlib.h>
#include <stdint.h>

#include "client.h"
#include "error.h"



tcp_server_client_array_t* tcp_server_client_array_create(size_t size) {
    if (size > SIZE_MAX / sizeof(tcp_server_client_t)) {
        return NULL;
    }
    tcp_server_client_array_t* return_data = malloc(sizeof(tcp_server_client_array_t));
    if (return_data == NULL) {
        return NULL;
    }

    return_data->array = (tcp_server_client_t*) calloc(size, sizeof(tcp_server_client_t));

    if (return_data->array == NULL) {
        free(return_data);
        return NULL;
    }

    return_data->size = size;

    return return_data;
}

void tcp_server_client_array_destroy(tcp_server_client_array_t* client_arr) {
    if (client_arr == NULL) {
        return;
    }

    if (client_arr->array != NULL) {
        free(client_arr->array);
    }

    free(client_arr);
}

tcp_server_client_t* tcp_server_client_create(struct sockaddr_in address) {
    tcp_server_client_t* client = (tcp_server_client_t*) calloc(1, sizeof(tcp_server_client_t));
    if (client == NULL) {
        return NULL;
    }

    client->address = address;

    return client;
}

void tcp_server_client_destroy(tcp_server_client_t* client) {
    if (client == NULL) {
        return;
    }

    free(client);
}
