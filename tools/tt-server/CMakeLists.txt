cmake_minimum_required(VERSION 3.20)
project(tt-server LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()

option(TT_SERVER_STATIC "Link OpenSSL and the C++ library into the program" OFF)
if(TT_SERVER_STATIC)
    set(OPENSSL_USE_STATIC_LIBS ON)
endif()
if(APPLE AND NOT OPENSSL_ROOT_DIR AND EXISTS /opt/homebrew/opt/openssl@3)
    set(OPENSSL_ROOT_DIR /opt/homebrew/opt/openssl@3)
endif()
find_package(OpenSSL 3.0 REQUIRED COMPONENTS SSL Crypto)
find_package(Threads REQUIRED)

set(EMBEDDED_HEADER "${CMAKE_CURRENT_BINARY_DIR}/generated/embedded_files.h")
set(EMBEDDED_FILES titles/table-tennis.json web/index.html web/guide.css web/guide.js)
add_custom_command(
    OUTPUT "${EMBEDDED_HEADER}"
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${CMAKE_CURRENT_SOURCE_DIR}" "-DOUTPUT=${EMBEDDED_HEADER}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/embed_files.cmake"
    DEPENDS ${EMBEDDED_FILES} cmake/embed_files.cmake
    VERBATIM)

add_library(tt-server-core STATIC
    src/deferred_responses.cpp
    src/encoding.cpp
    src/http_runtime.cpp
    src/leaderboards.cpp
    src/persistent_state.cpp
    src/relay.cpp
    src/service.cpp
    src/service_sessions.cpp
    src/service_social.cpp
    src/service_stats.cpp
    src/skill.cpp
    src/title.cpp)
target_include_directories(tt-server-core PUBLIC src)
target_include_directories(tt-server-core SYSTEM PUBLIC third_party)
target_link_libraries(tt-server-core PUBLIC OpenSSL::SSL OpenSSL::Crypto Threads::Threads)
if(WIN32)
    target_link_libraries(tt-server-core PUBLIC ws2_32)
endif()
if(MSVC)
    target_compile_options(tt-server-core PRIVATE /W4)
else()
    target_compile_options(tt-server-core PRIVATE -Wall -Wextra -Wno-missing-field-initializers)
endif()

add_executable(tt-server src/main.cpp "${EMBEDDED_HEADER}")
target_include_directories(tt-server PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_link_libraries(tt-server PRIVATE tt-server-core)
if(TT_SERVER_STATIC AND NOT APPLE AND NOT MSVC)
    target_link_options(tt-server PRIVATE -static-libstdc++ -static-libgcc)
endif()
install(TARGETS tt-server RUNTIME DESTINATION bin)

include(CTest)
if(BUILD_TESTING)
    foreach(name http_runtime persistent_state rules relay)
        add_executable(${name}_test tests/${name}_test.cpp)
        target_link_libraries(${name}_test PRIVATE tt-server-core)
        target_compile_definitions(${name}_test PRIVATE
            TT_SERVER_TITLES="${CMAKE_CURRENT_SOURCE_DIR}/titles")
        add_test(NAME ${name} COMMAND ${name}_test)
    endforeach()
    find_package(Python3 COMPONENTS Interpreter)
    if(Python3_FOUND)
        add_test(NAME service COMMAND Python3::Interpreter
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/service_test.py" $<TARGET_FILE:tt-server>)
    endif()
endif()
