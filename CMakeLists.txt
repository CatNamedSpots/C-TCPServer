cmake_minimum_required(VERSION 3.20)
project(c_tcpserver LANGUAGES C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

option(ENABLE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

add_library(project_options INTERFACE)
target_compile_options(project_options INTERFACE
    -Wall -Wextra -Wpedantic -Wshadow -Wconversion
    -Wstrict-prototypes -Wmissing-prototypes
)

if(ENABLE_SANITIZERS)
    target_compile_options(project_options INTERFACE
        -fsanitize=address,undefined -fno-omit-frame-pointer
        -fno-sanitize-recover=undefined
    )
    target_link_options(project_options INTERFACE -fsanitize=address,undefined)
endif()

add_library(${PROJECT_NAME}_core STATIC
    src/server.c
    src/error.c
    src/polling.c
    include/polling.h
)
target_compile_definitions(${PROJECT_NAME}_core PRIVATE _GNU_SOURCE=)
target_include_directories(${PROJECT_NAME}_core PUBLIC include)
target_link_libraries(${PROJECT_NAME}_core PRIVATE project_options)

add_executable(${PROJECT_NAME} src/main.c)
target_link_libraries(${PROJECT_NAME} PRIVATE ${PROJECT_NAME}_core project_options)

add_custom_target(run COMMAND ${PROJECT_NAME} USES_TERMINAL)

include(CTest)
if(BUILD_TESTING)
    add_subdirectory(test)
endif()
