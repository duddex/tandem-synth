cmake_minimum_required(VERSION 3.22.1)
project(tandem_android C CXX)

# The same C core the desktop build uses.
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../../../../core core)

find_package(oboe REQUIRED CONFIG)

add_library(tandem_jni SHARED engine.cpp jni.cpp)
target_compile_features(tandem_jni PRIVATE cxx_std_17)
target_compile_options(tandem_jni PRIVATE -Wall -Wextra)
target_link_libraries(tandem_jni PRIVATE tandem_core tandem_fx oboe::oboe log)
# Google Play requires support for 16 KB memory pages.
target_link_options(tandem_jni PRIVATE "-Wl,-z,max-page-size=16384")
