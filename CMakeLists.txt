cmake_minimum_required(VERSION 3.29)
project(TaffyCC)

set(CMAKE_CXX_STANDARD 26)

find_package(LLVM REQUIRED CONFIG)
include_directories(${LLVM_INCLUDE_DIRS})
include_directories(include)


add_library(taffycc_lexer STATIC
        src/lexer/lexer.cpp
        include/taffycc/lexer.h
)

add_executable(TaffyCC
        src/main.cpp
        include/taffycc/ast.h
        src/parser/parser.cpp
        include/taffycc/parser.h
)
target_link_libraries(TaffyCC PRIVATE taffycc_lexer)

enable_testing()
find_package(GTest REQUIRED)  # 系统安装的 gtest
include_directories(${GTEST_INCLUDE_DIRS})
add_executable(test_lexer
        tests/test_lexer.cpp
)
target_link_libraries(test_lexer PRIVATE
        taffycc_lexer
        GTest::GTest
        GTest::Main   # 这个库提供 main() 入口
)

# 让 CTest 自动发现并运行测试
include(GoogleTest)
gtest_discover_tests(test_lexer)

