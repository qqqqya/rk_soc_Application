cmake_minimum_required(VERSION 3.16)

# ==================================================
# 1. 项目基本信息
# ==================================================
set(APP_PROJECT_NAME "rk3576_demo")
set(APP_EXE_NAME "timer_enc_ver_circlebuf")

project(${APP_PROJECT_NAME}
    VERSION 1.0.0
    LANGUAGES C
)

# ==================================================
# 2. C 语言配置
# ==================================================
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

# 生成 compile_commands.json，方便 VSCode 代码分析
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# 默认使用 Debug
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

# ==================================================
# 3. 编译选项
# ==================================================
add_executable(${APP_EXE_NAME})

# # # 新增一个独立的协议测试程序
#     add_executable(protocol_test
#         # main.c############################
#         tests/test_protocol.c   #内部有main函数的入口 就不用再添加main.c
#         protocol/protocol.c
#     )

#     # 为测试程序添加协议头文件搜索路径
#     target_include_directories(protocol_test PRIVATE
#         ${CMAKE_CURRENT_SOURCE_DIR}/protocol
#     )


# Add sources to executable
target_sources(${APP_EXE_NAME} PRIVATE
    # Add user sources here
    Core/src/main.c

    Core/src/sample_queue.c
    Core/src/gateway.c

    DRIVER/encoder/as5047p.c
    DRIVER/spi/spi.c
)
# 头文件搜索路径，让 main.c 能找到 protocol.h
target_include_directories(${APP_EXE_NAME} PRIVATE
    Core/include
    DRIVER/encoder
    DRIVER/spi
)


# GNU/Linux 特性宏，例如 cfmakeraw()
target_compile_definitions(${APP_EXE_NAME} PRIVATE
    _DEFAULT_SOURCE
)

target_compile_options(${APP_EXE_NAME} PRIVATE
    -Wall
    -Wextra
    -Wpedantic
    $<$<CONFIG:Debug>:-g3>
)

# ==================================================
# 4. 链接选项
# ==================================================
find_package(Threads REQUIRED)
target_link_libraries(${APP_EXE_NAME} PRIVATE Threads::Threads)

option(RK_UART_STATIC_LINK "Static link executable" ON)

if(RK_UART_STATIC_LINK)
    target_link_options(${APP_EXE_NAME} PRIVATE
        -static
    )
endif()
