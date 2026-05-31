cmake_minimum_required(VERSION 3.16)

project(mrag LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if (EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/json/CMakeLists.txt")
    add_subdirectory(third_party/json)
else()
    include(FetchContent)
    FetchContent_Declare(
        nlohmann_json
        URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    )
    FetchContent_MakeAvailable(nlohmann_json)
endif()

if (EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/llama.cpp/CMakeLists.txt")
    add_subdirectory(third_party/llama.cpp)
else()
    include(FetchContent)
    FetchContent_Declare(
        llama_cpp
        GIT_REPOSITORY https://github.com/ggml-org/llama.cpp.git
        GIT_TAG master
    )
    FetchContent_MakeAvailable(llama_cpp)
endif()

add_executable(mrag
    src/main.cc
    src/config.cc
    src/chunk.cc
    src/document.cc
    src/vectordatabase.cc
    src/llamamodel.cc
    src/embeddingengine.cc
    src/generationengine.cc
    src/mragapp.cc
)

target_include_directories(mrag
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(mrag
    PRIVATE
        llama
        ggml
        nlohmann_json::nlohmann_json
)
