cmake_minimum_required(VERSION 3.20)
project(combinatorial_testing LANGUAGES CXX)

add_executable(ct-helper src/main.cpp)
target_compile_features(ct-helper PRIVATE cxx_std_17)
set_target_properties(ct-helper PROPERTIES CXX_EXTENSIONS OFF)

if(MSVC)
  set_property(TARGET ct-helper PROPERTY MSVC_RUNTIME_LIBRARY MultiThreaded)
  target_compile_options(ct-helper PRIVATE /utf-8 /W4)
else()
  target_compile_options(ct-helper PRIVATE -Wall -Wextra -Wpedantic)
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    target_link_options(ct-helper PRIVATE -static-libstdc++ -static-libgcc)
  endif()
endif()

install(TARGETS ct-helper RUNTIME DESTINATION .)
