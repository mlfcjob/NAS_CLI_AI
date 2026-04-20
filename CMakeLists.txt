cmake_minimum_required(VERSION 3.16)
project(nas_client_mvp LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(nas_client
    src/main.cpp
    src/local_mapped_client.cpp
    src/protocol_factory.cpp
    src/connection_manager.cpp
)

target_include_directories(nas_client PRIVATE include)
