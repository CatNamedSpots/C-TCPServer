#ifndef C_TCP_SERVER_ERROR_H_
#define C_TCP_SERVER_ERROR_H_

// not sure about the NO_ERROR_VALUE being here
typedef enum {
    NO_ERROR_VALUE = 0,
    TCP_SERVER_OK,
    TCP_SERVER_MALLOC_FAILED,
    TCP_SERVER_SOCKET_FAILED,
    TCP_SERVER_SETSOCKOPT_FAILED,
    TCP_SERVER_BIND_FAILED,
    TCP_SERVER_LISTEN_FAILED,
    TCP_SERVER_ACCEPT_FAILED,
} c_tcp_server_error_enum_t;

typedef struct  {
    c_tcp_server_error_enum_t error_type;
    int error_value;
    char* message;
} c_tcp_server_error_t;

c_tcp_server_error_t tcp_server_error_create(c_tcp_server_error_enum_t error_type, int error_value);
const char* tcp_server_error_message(c_tcp_server_error_enum_t error_type);

#endif
