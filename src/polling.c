#include "polling.h"
#include <stdlib.h>

fds_table* create_table(size_t max_connections) {
    fds_table* data = (fds_table*) malloc(sizeof(fds_table));
    if (data == NULL) {
        return NULL;
    }

    data->size = max_connections;
    data->table = (struct pollfd*) malloc(sizeof(struct pollfd) * max_connections + 1);

    if (data->table == NULL) {
        free(data);
        return NULL;
    }

    return data;
}

void destroy_table(fds_table* table) {
    free(table->table);
    free(table);
}
