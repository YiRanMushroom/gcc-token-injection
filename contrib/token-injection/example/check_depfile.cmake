# cmake -DDEPFILE=<file> -DNEEDLE=<text> -P check_depfile.cmake
# Fails unless the dependency file mentions NEEDLE.
file(READ "${DEPFILE}" content)
string(FIND "${content}" "${NEEDLE}" pos)
if(pos EQUAL -1)
  message(FATAL_ERROR "${NEEDLE} is not in ${DEPFILE}:\n${content}")
endif()
message(STATUS "${NEEDLE} is in ${DEPFILE}")
