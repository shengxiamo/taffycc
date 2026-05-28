cmake_minimum_required(VERSION 3.29)
project(TaffyCC)

set(CMAKE_CXX_STANDARD 26)

find_package(LLVM REQUIRED CONFIG)
include_directories(${LLVM_INCLUDE_DIRS})
include_directories(include)

add_executable(TaffyCC src/main.cpp
        src/lexer/lexer.cpp
        include/taffycc/lexer.h)
