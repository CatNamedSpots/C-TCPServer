include(FetchContent)
FetchContent_Declare(unity
    GIT_REPOSITORY https://github.com/ThrowTheSwitch/Unity.git
    GIT_TAG v2.6.1
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(unity)

add_executable(test_server test_server.c)
target_link_libraries(test_server PRIVATE c_tcpserver_core project_options unity)
target_link_options(test_server PRIVATE -Wl,--wrap=fdt_register_fd -Wl,--wrap=tcp_server_client_array_create -Wl,--wrap=tcp_server_client_array_destroy)
add_test(NAME server_socket COMMAND test_server)

add_executable(test_start_server test_start_server.c)
target_link_libraries(test_start_server PRIVATE c_tcpserver_core project_options unity)
target_link_options(test_start_server PRIVATE -Wl,--wrap=listen -Wl,--wrap=poll)
add_test(NAME server_listen COMMAND test_start_server)
set_tests_properties(server_listen PROPERTIES TIMEOUT 10)

add_executable(test_polling test_polling.c)
target_link_libraries(test_polling PRIVATE c_tcpserver_core project_options unity)
target_link_options(test_polling PRIVATE -Wl,--wrap=malloc -Wl,--wrap=free)
add_test(NAME polling_table COMMAND test_polling)
set_tests_properties(polling_table PROPERTIES TIMEOUT 10)
set_tests_properties(server_socket PROPERTIES TIMEOUT 10)

add_executable(test_client test_client.c)
target_link_libraries(test_client PRIVATE c_tcpserver_core project_options unity)
target_link_options(test_client PRIVATE -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=free)
add_test(NAME client_storage COMMAND test_client)
# Keep allocation failure probes independent if the constructor crashes.
add_test(NAME client_header_failure COMMAND test_client header)
add_test(NAME client_storage_failure COMMAND test_client storage)
set_tests_properties(client_storage client_header_failure client_storage_failure PROPERTIES TIMEOUT 10)

add_executable(test_io test_io.c)
target_link_libraries(test_io PRIVATE c_tcpserver_core project_options unity)
target_link_options(test_io PRIVATE -Wl,--wrap=listen -Wl,--wrap=poll -Wl,--wrap=send)
add_test(NAME client_io COMMAND test_io)
set_tests_properties(client_io PROPERTIES TIMEOUT 10)
