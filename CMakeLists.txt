cmake_minimum_required(VERSION 3.16)
project(nas_client_mvp LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(nas_client
    src/main.cpp
    src/local_mapped_client.cpp
    src/curl_protocol_client.cpp
    src/libsmb2_protocol_client.cpp
    src/libnfs_protocol_client.cpp
    src/protocol_factory.cpp
    src/connection_manager.cpp
    src/connection_store.cpp
    src/logger.cpp
    src/credential_store.cpp
)

target_include_directories(nas_client PRIVATE include)
if (WIN32)
    target_link_libraries(nas_client PRIVATE crypt32 ws2_32)
endif()

find_package(CURL)
if (CURL_FOUND)
    target_compile_definitions(nas_client PRIVATE HAS_CURL=1)
    target_link_libraries(nas_client PRIVATE CURL::libcurl)
endif()

find_package(PkgConfig)
if (PkgConfig_FOUND)
    pkg_check_modules(LIBDSM libdsm)
    if (LIBDSM_FOUND)
        target_compile_definitions(nas_client PRIVATE HAS_LIBDSM=1)
        target_include_directories(nas_client PRIVATE ${LIBDSM_INCLUDE_DIRS})
        # libdsm depends on libtasn1 and libiconv (see pkg-config Libs.private)
        target_link_libraries(nas_client PRIVATE ${LIBDSM_LIBRARIES} -ltasn1 -liconv)
    endif()

    pkg_check_modules(LIBNFS libnfs)
    if (LIBNFS_FOUND)
        target_compile_definitions(nas_client PRIVATE HAS_LIBNFS=1)
        target_include_directories(nas_client PRIVATE ${LIBNFS_INCLUDE_DIRS})
        target_link_libraries(nas_client PRIVATE ${LIBNFS_LIBRARIES})
    endif()
endif()
