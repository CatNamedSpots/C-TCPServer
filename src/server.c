#include "error.h"

const char* tcp_server_error_message(c_tcp_server_error_enum_t error_type) {
    switch (error_type) {
        case TCP_SERVER_OK: return "Success";
        case TCP_SERVER_MALLOC_FAILED: return "Memory allocation failed";
        case TCP_SERVER_SOCKET_FAILED: return "Socket creation failed";
        case TCP_SERVER_SETSOCKOPT_FAILED: return "Setting socket options failed";
        case TCP_SERVER_BIND_FAILED: return "Socket binding failed";
        case TCP_SERVER_LISTEN_FAILED: return "Listening failed";
        case TCP_SERVER_ACCEPT_FAILED: return "Accepting connection failed";
        case TCP_SERVER_INET_PTON_FAILED: return "inet_pton call failed";
        case TCP_SERVER_NO_SPACE: return "Not enough space";
        case TCP_SERVER_NOT_FOUND: return "Not fount";
        case TCP_SERVER_FDT_CREATE_FAILED: return "FDT table creation failed";
        default: return "Unknown error";
    }
}

c_tcp_server_error_t tcp_server_error_create(c_tcp_server_error_enum_t error_type, int error_value) {
    return (c_tcp_server_error_t) {
        .error_type = error_type,
        .error_value = error_value,
        .message = tcp_server_error_message(error_type)
    };
}

c_tcp_server_error_t tcp_server_error_create_with_message(c_tcp_server_error_enum_t error_type, int error_value, const char* message) {
    return (c_tcp_server_error_t) {
        .error_type = error_type,
        .error_value = error_value,
        .message = message
    };
}
