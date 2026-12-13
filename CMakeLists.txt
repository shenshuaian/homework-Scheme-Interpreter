cmake_minimum_required(VERSION 4.2)
project(Scheme_Pro LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(UTILITY
    src/Exception.cpp
    src/Frame.cpp
    src/Datum.cpp
)
target_include_directories(UTILITY PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")

add_library(SCHEME_LIB
    src/Reader.cpp
    src/Analyzer.cpp
    src/Evaluator.cpp
    src/Expander.cpp
)
target_link_libraries(SCHEME_LIB PUBLIC UTILITY)

add_executable(SCHEME_INT src/main.cpp)
target_link_libraries(SCHEME_INT PRIVATE SCHEME_LIB)