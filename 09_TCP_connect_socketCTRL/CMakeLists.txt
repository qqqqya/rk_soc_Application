
cmake_minimum_required(VERSION 3.16)

# 统一工程名称
set(APP_NAME socket_demo)

project(${APP_NAME} LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# ========================================
# TCP可执行目标
# ========================================

add_executable(tcp_server tcp/tcp_server.c spi/spi.c)

add_executable(tcp_client tcp/tcp_client.c spi/spi.c)

# ========================================
# UDP可执行目标
# 完成UDP代码之后取消以下注释
# ========================================

add_executable(udp_server udp/udp_server.c)
add_executable(udp_client udp/udp_client.c)

# 将所有可执行目标统一放入变量
set(APP_TARGETS
    tcp_server
    tcp_client
    udp_server
    udp_client
)

# 为每一个可执行目标统一配置
foreach(TARGET_NAME IN LISTS APP_TARGETS)

    target_include_directories(${TARGET_NAME} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/common
        ${CMAKE_CURRENT_SOURCE_DIR}/tcp
        ${CMAKE_CURRENT_SOURCE_DIR}/spi
    )

    target_compile_options(${TARGET_NAME} PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        $<$<CONFIG:Debug>:-O0>
        $<$<CONFIG:Debug>:-g3>
    )

    # ARM64交叉编译时沿用之前的静态链接方式
    if(CMAKE_CROSSCOMPILING)
        target_link_options(${TARGET_NAME} PRIVATE
            -static
        )
    endif()

endforeach()
