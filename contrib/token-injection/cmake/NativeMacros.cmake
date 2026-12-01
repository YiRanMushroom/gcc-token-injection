# Native metafunctions (std::meta::native_call) for CMake.
#
#   include(NativeMacros)
#   add_library(my_macros MODULE macros.cpp)
#   target_native_macros(app PRIVATE my_macros)
#
# target_native_macros(<target> <PRIVATE|PUBLIC|INTERFACE> <macro-lib>...)
#
# Every <macro-lib> is a MODULE (or SHARED) library target built with the
# same compiler (host == target).  The call
#   - adds -fnative-macro-lib=$<TARGET_FILE:lib> to the compile options of
#     <target> (and of its consumers for PUBLIC and INTERFACE),
#   - makes <target> build after the libraries,
#   - makes the objects of <target> recompile when a library file changes
#     (not for INTERFACE; consumers of a PUBLIC use get the option but not
#     the dependency).

function(target_native_macros target scope)
  set(libs ${ARGN})
  foreach(lib IN LISTS libs)
    target_compile_options(${target} ${scope}
      "-fnative-macro-lib=$<TARGET_FILE:${lib}>")
  endforeach()
  if(scope STREQUAL "INTERFACE")
    return()
  endif()
  add_dependencies(${target} ${libs})

  # OBJECT_DEPENDS takes plain paths, so the libraries are represented by
  # a stamp file that is rewritten whenever one of them is relinked.
  set(stamp "${CMAKE_CURRENT_BINARY_DIR}/${target}.native-macros.stamp")
  set(files)
  foreach(lib IN LISTS libs)
    list(APPEND files "$<TARGET_FILE:${lib}>")
  endforeach()
  add_custom_command(OUTPUT "${stamp}"
    COMMAND ${CMAKE_COMMAND} -E touch "${stamp}"
    DEPENDS ${libs} ${files}
    COMMENT "Native macro libraries of ${target} changed")
  add_custom_target(${target}-native-macros DEPENDS "${stamp}")
  add_dependencies(${target} ${target}-native-macros)
  get_target_property(srcs ${target} SOURCES)
  set_property(SOURCE ${srcs} APPEND PROPERTY OBJECT_DEPENDS "${stamp}")
endfunction()
