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

add_executable(test_start_server test_start_server.c)
target_link_libraries(test_start_server PRIVATE c_tcpserver_core project_options unity)
target_link_options(test_start_server PRIVATE -Wl,--wrap=listen -Wl,--wrap=accept)
add_test(NAME server_listen COMMAND test_start_server)
set_tests_properties(server_listen PROPERTIES TIMEOUT 10)

add_executable(test_polling test_polling.c)
target_link_libraries(test_polling PRIVATE c_tcpserver_core project_options unity)
target_link_options(test_polling PRIVATE -Wl,--wrap=malloc -Wl,--wrap=free)
add_test(NAME polling_table COMMAND test_polling)
set_tests_properties(polling_table PROPERTIES TIMEOUT 10)
