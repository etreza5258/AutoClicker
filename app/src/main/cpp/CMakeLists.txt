cmake_minimum_required(VERSION 3.22.1)
project(touchseq)
add_executable(touchseq touchseq.cpp)
target_compile_features(touchseq PRIVATE cxx_std_17)
target_compile_options(touchseq PRIVATE -O2 -Wall -Wextra)
set_target_properties(touchseq PROPERTIES
 RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/../../../build/generated/touchseq/${ANDROID_ABI}"
 RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_CURRENT_SOURCE_DIR}/../../../build/generated/touchseq/${ANDROID_ABI}"
 RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_CURRENT_SOURCE_DIR}/../../../build/generated/touchseq/${ANDROID_ABI}"
)