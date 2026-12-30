set(text "#pragma once
#undef PROJECT_GIT_ID\n")

execute_process(
  COMMAND "${GIT_EXECUTABLE}" rev-parse --short=7 HEAD
  WORKING_DIRECTORY "${SOURCE_DIR}"
  OUTPUT_VARIABLE git_id
  OUTPUT_STRIP_TRAILING_WHITESPACE
  RESULT_VARIABLE result)
if(result EQUAL 0)
  string(APPEND text "#define PROJECT_GIT_ID \"${git_id}\"\n")
endif()

file(WRITE "${OUTPUT_FILE}.tmp" "${text}")
file(COPY_FILE "${OUTPUT_FILE}.tmp" "${OUTPUT_FILE}" ONLY_IF_DIFFERENT)
file(REMOVE "${OUTPUT_FILE}.tmp")
