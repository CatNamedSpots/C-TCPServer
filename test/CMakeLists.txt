include(FetchContent)
FetchContent_Declare(unity
    GIT_REPOSITORY https://github.com/ThrowTheSwitch/Unity.git
    GIT_TAG v2.6.1
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(unity)

add_executable(test_server test_server.c)
target_link_libraries(test_server PRIVATE c_tcpserver_core project_options unity)
add_test(NAME server_socket COMMAND test_server)

# The core currently omits error.c, which still uses the old constructor name.
# Keep the compatibility mapping local to the test build.
add_library(test_server_errors STATIC ../src/error.c)
target_include_directories(test_server_errors PRIVATE ../include)
target_compile_definitions(test_server_errors PRIVATE return_error=tcp_server_error_create)
target_link_libraries(test_server_errors PRIVATE project_options)
target_link_libraries(test_server PRIVATE test_server_errors)
