cmake_minimum_required(VERSION 3.22)
project(TaffyCC)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(LLVM REQUIRED CONFIG)
include_directories(${LLVM_INCLUDE_DIRS})
include_directories(include)

# LLVM 库链接
llvm_map_components_to_libnames(LLVM_LIBS core irreader support native)

add_library(taffycc_lexer STATIC
        src/lexer/lexer.cpp
        include/taffycc/lexer.h
)

add_library(taffycc_parser STATIC
        src/parser/parser.cpp
        include/taffycc/parser.h
        include/taffycc/ast.h
)
target_link_libraries(taffycc_parser PUBLIC taffycc_lexer)

add_library(taffycc_codegen STATIC
        src/codegen/codegen.cpp
        include/taffycc/codegen.h
        include/taffycc/ast.h
)
target_link_libraries(taffycc_codegen PUBLIC ${LLVM_LIBS})

add_executable(taffycc
        src/main.cpp
)
target_link_libraries(taffycc PRIVATE taffycc_parser taffycc_codegen ${LLVM_LIBS})

enable_testing()
find_package(GTest REQUIRED)  # 系统安装的 gtest
include_directories(${GTEST_INCLUDE_DIRS})
add_executable(test_lexer
        tests/test_lexer.cpp
)
target_link_libraries(test_lexer PRIVATE
        taffycc_lexer
        GTest::GTest
        GTest::Main
)

add_executable(test_parser
        tests/test_parser.cpp
)
target_link_libraries(test_parser PRIVATE
        taffycc_parser
        GTest::GTest
        GTest::Main
)

# 让 CTest 自动发现并运行测试
include(GoogleTest)
gtest_discover_tests(test_lexer)
gtest_discover_tests(test_parser)

