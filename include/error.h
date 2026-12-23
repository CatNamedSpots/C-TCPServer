#ifndef C_TCP_SERVER_ERROR_H_
#define C_TCP_SERVER_ERROR_H_


typedef enum {
    NO_ERROR_VALUE = 0,
} c_tcp_server_system_error;

typedef enum {
    TCP_SERVER_OK,
    TCP_SERVER_NO_SPACE,
    TCP_SERVER_INVALID_FD,
    TCP_SERVER_FDT_CREATE_FAILED,
    TCP_SERVER_FDT_DELETE_FAILED,
    TCP_SERVER_NOT_FOUND,
    TCP_SERVER_MALLOC_FAILED,
    TCP_SERVER_SOCKET_FAILED,
    TCP_SERVER_SETSOCKOPT_FAILED,
    TCP_SERVER_GETSOCKOPT_FAILED,
    TCP_SERVER_BIND_FAILED,
    TCP_SERVER_LISTEN_FAILED,
    TCP_SERVER_ACCEPT_FAILED,
    TCP_SERVER_INET_PTON_FAILED,
    TCP_SERVER_POLL_FAILED,
    TCP_SERVER_CLOSE,
    TCP_SERVER_POLLERR
} c_tcp_server_error_enum_t;

typedef struct  {
    c_tcp_server_error_enum_t error_type;
    int error_value;
    const char* message;
} c_tcp_server_error_t;

c_tcp_server_error_t tcp_server_error_create(c_tcp_server_error_enum_t error_type, int error_value);
c_tcp_server_error_t tcp_server_error_create_with_message(c_tcp_server_error_enum_t error_type, int error_value, const char* message);
const char* tcp_server_error_message(c_tcp_server_error_enum_t error_type);

#endif
