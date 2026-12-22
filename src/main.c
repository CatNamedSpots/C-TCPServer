#include "server.h"
#include <stdint.h>

int main(void)
{
    const char* ip = "128.0.0.1";

    tcp_server_create_response_t server = create_tcp_server(ip, 4456);
}
