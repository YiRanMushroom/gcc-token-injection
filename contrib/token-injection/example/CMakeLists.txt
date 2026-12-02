cmake_minimum_required(VERSION 3.20)
project(native_macros_example CXX)

set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../cmake")
include(NativeMacros)

# The native metafunctions: ordinary run-time code, loaded by the compiler.
# structured.cpp uses the structured interface (token_injection_native.h
# and the C++ layer token_injection_native.hpp).
add_library(example_macros MODULE macros.cpp structured.cpp)
target_include_directories(example_macros PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/../include")
# The library is plain C++17; it does not need reflection.
set_target_properties(example_macros PROPERTIES CXX_STANDARD 17)

add_executable(app main.cpp)
target_compile_options(app PRIVATE -ftoken-injection)
target_include_directories(app PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../include")
target_compile_definitions(app PRIVATE
  "SHADER_PATH=\"${CMAKE_CURRENT_SOURCE_DIR}/shader.glsl\"")
# Recompile when the embedded file changes.
set_property(SOURCE main.cpp APPEND PROPERTY
  OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/shader.glsl")
target_native_macros(app PRIVATE example_macros)

enable_testing()
add_test(NAME app COMMAND app)
set_tests_properties(app PROPERTIES PASS_REGULAR_EXPRESSION
  "void main\\(\\) { gl_FragColor = vec4\\(1\\.0\\); }\n.*point: 1 2 3\nshape: 8 2.5\naccessors: .*get_in.*\nfields \\(2\\): id=4 weight=0.5\n")

# Native functions that report a failure: their messages are compile errors.
separate_arguments(cxx_flags NATIVE_COMMAND "${CMAKE_CXX_FLAGS}")
set(compile_check ${CMAKE_CXX_COMPILER} ${cxx_flags}
  -std=c++26 -ftoken-injection "-fnative-macro-lib=$<TARGET_FILE:example_macros>"
  "-I${CMAKE_CURRENT_SOURCE_DIR}/../include" -fsyntax-only)
add_test(NAME missing_file COMMAND ${compile_check}
  "${CMAKE_CURRENT_SOURCE_DIR}/missing.cpp")
set_tests_properties(missing_file PROPERTIES PASS_REGULAR_EXPRESSION
  "embed_file: cannot open no-such-file.glsl")
add_test(NAME structured_not_class COMMAND ${compile_check} -DCASE=1
  "${CMAKE_CURRENT_SOURCE_DIR}/errors.cpp")
set_tests_properties(structured_not_class PROPERTIES PASS_REGULAR_EXPRESSION
  "reflection 'int' is not a class type")
add_test(NAME structured_version COMMAND ${compile_check} -DCASE=2
  "${CMAKE_CURRENT_SOURCE_DIR}/errors.cpp")
set_tests_properties(structured_version PROPERTIES PASS_REGULAR_EXPRESSION
  "needs version 99 of the structured interface; the compiler provides 1")
add_test(NAME structured_bad_handle COMMAND ${compile_check} -DCASE=3
  "${CMAKE_CURRENT_SOURCE_DIR}/errors.cpp")
set_tests_properties(structured_bad_handle PROPERTIES PASS_REGULAR_EXPRESSION
  "used an invalid handle: seq_at: 12345 is not a valid token sequence handle")
