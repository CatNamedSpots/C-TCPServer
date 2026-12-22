#ifndef C_TCP_POLLING_H_
#define C_TCP_POLLING_H_

#include <stddef.h>
#include <poll.h>

typedef struct {
    size_t size;
    struct pollfd* table;
} fds_table;

fds_table* create_table(size_t max_connections);
void destroy_table(fds_table* table);

#endif
