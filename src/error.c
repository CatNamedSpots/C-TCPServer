#include "error.h"

const char* tcp_server_error_message(c_tcp_server_error_enum_t error_type) {
    switch (error_type) {
        case TCP_SERVER_ERROR_OK: return "Success";
        case TCP_SERVER_ERROR_MALLOC_FAILED: return "Memory allocation failed";
        case TCP_SERVER_ERROR_SOCKET_FAILED: return "Socket creation failed";
        case TCP_SERVER_ERROR_SETSOCKOPT_FAILED: return "Setting socket options failed";
        case TCP_SERVER_ERROR_BIND_FAILED: return "Socket binding failed";
        case TCP_SERVER_ERROR_LISTEN_FAILED: return "Listening failed";
        case TCP_SERVER_ERROR_ACCEPT_FAILED: return "Accepting connection failed";
        case TCP_SERVER_ERROR_INET_PTON_FAILED: return "inet_pton call failed";
        case TCP_SERVER_ERROR_NO_SPACE: return "Not enough space";
        case TCP_SERVER_ERROR_NOT_FOUND: return "Not fount";
        case TCP_SERVER_ERROR_FDT_CREATE_FAILED: return "FDT table creation failed";
        case TCP_SERVER_ERROR_FDT_REGISTER_FAILED: return "Listener registration failed";
        case TCP_SERVER_ERROR_GETSOCKNAME_FAILED: return "Reading bound address failed";
        default: return "Unknown error";
    }
}

tcp_server_error_t tcp_server_error_create(c_tcp_server_error_enum_t error_type, int error_value) {
    return (tcp_server_error_t) {
        .error_type = error_type,
        .error_value = error_value,
        .message = tcp_server_error_message(error_type)
    };
}

tcp_server_error_t tcp_server_error_create_with_message(c_tcp_server_error_enum_t error_type, int error_value, const char* message) {
    return (tcp_server_error_t) {
        .error_type = error_type,
        .error_value = error_value,
        .message = message
    };
}
