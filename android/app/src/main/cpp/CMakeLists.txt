cmake_minimum_required(VERSION 3.22.1)
project(jbklmm LANGUAGES C CXX)

include(FetchContent)

# Keep the llama.cpp API pinned so Android builds are reproducible.
set(LLAMA_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(LLAMA_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(LLAMA_BUILD_SERVER OFF CACHE BOOL "" FORCE)
set(LLAMA_BUILD_COMMON OFF CACHE BOOL "" FORCE)
set(GGML_NATIVE OFF CACHE BOOL "" FORCE)
set(GGML_OPENMP OFF CACHE BOOL "" FORCE)
set(GGML_LLAMAFILE OFF CACHE BOOL "" FORCE)
set(LLAMA_OPENSSL OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
    llama_cpp
    GIT_REPOSITORY https://github.com/ggml-org/llama.cpp.git
    GIT_TAG e38ea719bd29defbd8e5d11b5e1d799572cea45a
    GIT_SHALLOW FALSE
)
FetchContent_MakeAvailable(llama_cpp)

add_library(jbklmm SHARED native_bridge.cpp)
target_include_directories(jbklmm PRIVATE ${llama_cpp_SOURCE_DIR}/include)
find_library(android_log log)
target_link_libraries(jbklmm PRIVATE llama ${android_log})
