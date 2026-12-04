cmake_minimum_required(VERSION 3.20)
project(native_macros_example CXX)

set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../cmake")
include(NativeMacros)

# The native metafunctions: ordinary run-time code, loaded by the compiler.
# structured.cpp uses the structured interface (<gtl/native.h>
# and the C++ layer <gtl/native>).
add_library(example_macros MODULE macros.cpp structured.cpp wire_native.cpp
  native_eval_cxx17.cpp)
target_include_directories(example_macros PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/../include")
# The library is plain C++17; it does not need reflection.
set_target_properties(example_macros PROPERTIES CXX_STANDARD 17)

add_executable(app main.cpp)
target_compile_options(app PRIVATE -ftoken-injection)
target_include_directories(app PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../include")
target_compile_definitions(app PRIVATE
  "SHADER_PATH=\"${CMAKE_CURRENT_SOURCE_DIR}/shader.glsl\"")
# main.cpp is recompiled when shader.glsl changes: read_text (structured
# interface, version 2) adds it to the -MD output (test "depfile").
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
  "needs version 99 of the structured interface; the compiler provides 4")
add_test(NAME structured_bad_handle COMMAND ${compile_check} -DCASE=3
  "${CMAKE_CURRENT_SOURCE_DIR}/errors.cpp")
set_tests_properties(structured_bad_handle PROPERTIES PASS_REGULAR_EXPRESSION
  "used an invalid handle: seq_at: 12345 is not a valid token sequence handle")

# Version 2 of the table.
add_test(NAME structured_v2 COMMAND ${compile_check}
  "${CMAKE_CURRENT_SOURCE_DIR}/v2.cpp")
add_test(NAME structured_diagnostics COMMAND ${compile_check} -DCASE=4
  "${CMAKE_CURRENT_SOURCE_DIR}/errors.cpp")
set_tests_properties(structured_diagnostics PROPERTIES PASS_REGULAR_EXPRESSION
  "errors.cpp:19:65: warning: first argument is suspicious.*errors.cpp:19:71: error: second argument rejected.*errors.cpp:19:76: note: third argument noted")
add_test(NAME structured_token_error COMMAND ${compile_check} -DCASE=5
  "${CMAKE_CURRENT_SOURCE_DIR}/errors.cpp")
set_tests_properties(structured_token_error PROPERTIES PASS_REGULAR_EXPRESSION
  "errors.cpp:22:61: error: read_text: cannot open no-such-file.txt")
# Version 3: invoke by reflection.
add_test(NAME structured_v3 COMMAND ${compile_check}
  "${CMAKE_CURRENT_SOURCE_DIR}/v3.cpp")
# Wire types: class values as lists, both directions.
add_test(NAME structured_wire COMMAND ${compile_check}
  "${CMAKE_CURRENT_SOURCE_DIR}/wire.cpp")

# Native consteval functions (<gtl/native_eval>): native_eval_native.cpp
# (@native_consteval_implementation, the wire types of geo.hpp) is built by
# the compiler itself from source (-fnative-source=, cached in the build
# tree), or, in native_eval_prebuilt, as the library native_eval_lib;
# native_eval_cxx17.cpp, in example_macros, is plain C++17 (TIN_WIRE,
# TIN_CONSTEVAL).  The gtl headers are installed with the compiler, no -I.
add_test(NAME native_eval COMMAND ${compile_check}
  -freflection -fmetaclass -ftoken-reflections
  "-fnative-source=${CMAKE_CURRENT_SOURCE_DIR}/native_eval_native.cpp"
  "-fnative-cache=${CMAKE_CURRENT_BINARY_DIR}/native-cache"
  "${CMAKE_CURRENT_SOURCE_DIR}/native_eval.cpp")
add_library(native_eval_lib MODULE native_eval_native.cpp)
target_compile_options(native_eval_lib PRIVATE
  -freflection -ftoken-injection -fmetaclass -ftoken-reflections)
add_test(NAME native_eval_prebuilt COMMAND ${compile_check}
  -freflection -fmetaclass -ftoken-reflections
  "-fnative-macro-lib=$<TARGET_FILE:native_eval_lib>"
  "${CMAKE_CURRENT_SOURCE_DIR}/native_eval.cpp")
# Ninja folds the .d files of the build into .ninja_deps, so compile
# main.cpp once more with -MD -MF and look at that file.
add_test(NAME depfile_compile COMMAND ${compile_check}
  "-DSHADER_PATH=\"${CMAKE_CURRENT_SOURCE_DIR}/shader.glsl\""
  -MD -MF "${CMAKE_CURRENT_BINARY_DIR}/main.d"
  "${CMAKE_CURRENT_SOURCE_DIR}/main.cpp")
set_tests_properties(depfile_compile PROPERTIES FIXTURES_SETUP depfile)
add_test(NAME depfile COMMAND ${CMAKE_COMMAND}
  "-DDEPFILE=${CMAKE_CURRENT_BINARY_DIR}/main.d"
  -DNEEDLE=shader.glsl -P "${CMAKE_CURRENT_SOURCE_DIR}/check_depfile.cmake")
set_tests_properties(depfile PROPERTIES FIXTURES_REQUIRED depfile)
