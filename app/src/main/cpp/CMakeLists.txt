cmake_minimum_required(VERSION 3.22.1)
project(riyaz LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Oboe comes from the Maven prefab package declared in app/build.gradle.kts
find_package(oboe REQUIRED CONFIG)

add_library(riyaz SHARED
    engine/AudioEngine.cpp
    jni/native-lib.cpp)

target_compile_options(riyaz PRIVATE -Wall -Wextra -O2 -ffast-math)
target_link_libraries(riyaz oboe::oboe log)
