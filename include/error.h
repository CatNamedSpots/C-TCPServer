#ifndef C_TCP_SERVER_ERROR_H_
#define C_TCP_SERVER_ERROR_H_


typedef enum {
    NO_ERROR_VALUE = 0,
} c_tcp_server_system_error;

typedef enum {
    TCP_SERVER_ERROR_OK,
    TCP_SERVER_ERROR_NO_SPACE,
    TCP_SERVER_ERROR_INVALID_FD,
    TCP_SERVER_ERROR_MAX_CONNECTIONS_INVALID,
    TCP_SERVER_ERROR_FDT_CREATE_FAILED,
    TCP_SERVER_ERROR_FDT_DELETE_FAILED,
    TCP_SERVER_ERROR_FDT_REGISTER_FAILED,
    TCP_SERVER_ERROR_CLIENT_ARRAY_FAILED,
    TCP_SERVER_ERROR_NOT_FOUND,
    TCP_SERVER_ERROR_MALLOC_FAILED,
    TCP_SERVER_ERROR_SOCKET_FAILED,
    TCP_SERVER_ERROR_SETSOCKOPT_FAILED,
    TCP_SERVER_ERROR_GETSOCKOPT_FAILED,
    TCP_SERVER_ERROR_BIND_FAILED,
    TCP_SERVER_ERROR_LISTEN_FAILED,
    TCP_SERVER_ERROR_ACCEPT_FAILED,
    TCP_SERVER_ERROR_INET_PTON_FAILED,
    TCP_SERVER_ERROR_POLL_FAILED,
    TCP_SERVER_ERROR_CLOSE,
    TCP_SERVER_ERROR_POLLERR,
    TCP_SERVER_ERROR_GETSOCKNAME_FAILED,

} c_tcp_server_error_enum_t;

typedef struct  {
    c_tcp_server_error_enum_t error_type;
    int error_value;
    const char* message;
} tcp_server_error_t;

tcp_server_error_t tcp_server_error_create(c_tcp_server_error_enum_t error_type, int error_value);
tcp_server_error_t tcp_server_error_create_with_message(c_tcp_server_error_enum_t error_type, int error_value, const char* message);
const char* tcp_server_error_message(c_tcp_server_error_enum_t error_type);

#endif
