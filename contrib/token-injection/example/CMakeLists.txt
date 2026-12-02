cmake_minimum_required(VERSION 3.20)
project(native_macros_example CXX)

set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../cmake")
include(NativeMacros)

# The native metafunctions: ordinary run-time code, loaded by the compiler.
add_library(example_macros MODULE macros.cpp)

add_executable(app main.cpp)
target_compile_options(app PRIVATE -ftoken-injection)
target_compile_definitions(app PRIVATE
  "SHADER_PATH=\"${CMAKE_CURRENT_SOURCE_DIR}/shader.glsl\"")
# Recompile when the embedded file changes.
set_property(SOURCE main.cpp APPEND PROPERTY
  OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/shader.glsl")
target_native_macros(app PRIVATE example_macros)

enable_testing()
add_test(NAME app COMMAND app)
# A native function that reports a failure: its message is a compile error.
separate_arguments(cxx_flags NATIVE_COMMAND "${CMAKE_CXX_FLAGS}")
add_test(NAME missing_file COMMAND ${CMAKE_CXX_COMPILER} ${cxx_flags}
  -std=c++26 -ftoken-injection "-fnative-macro-lib=$<TARGET_FILE:example_macros>"
  -fsyntax-only "${CMAKE_CURRENT_SOURCE_DIR}/missing.cpp")
set_tests_properties(missing_file PROPERTIES PASS_REGULAR_EXPRESSION
  "embed_file: cannot open no-such-file.glsl")
set_tests_properties(app PROPERTIES PASS_REGULAR_EXPRESSION
  "void main\\(\\) { gl_FragColor = vec4\\(1\\.0\\); }\n.*point: 1 2 3\n")
