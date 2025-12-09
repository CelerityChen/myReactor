cmake_minimum_required(VERSION 3.10)

project(myReactor)

# 设置 C++ 标准
set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 设置编译选项
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra")

# 设置输出目录
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${PROJECT_SOURCE_DIR}/bin)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${PROJECT_SOURCE_DIR}/lib)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${PROJECT_SOURCE_DIR}/lib)

# 收集源文件（排除主程序文件）
file(GLOB SRC_LIST "*.cc")
list(REMOVE_ITEM SRC_LIST "${PROJECT_SOURCE_DIR}/EchoServer.cc")

# 创建共享库
add_library(myreactor SHARED ${SRC_LIST})

# 创建 EchoServer 可执行文件
add_executable(EchoServer EchoServer.cc)
target_link_libraries(EchoServer myreactor)
