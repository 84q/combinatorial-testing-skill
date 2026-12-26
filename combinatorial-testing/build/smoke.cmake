cmake_minimum_required(VERSION 3.20)

foreach(argument HELPER PICT CATALOG WORK_DIR)
  if(NOT DEFINED ${argument})
    message(FATAL_ERROR "Required: -D${argument}=...")
  endif()
endforeach()
file(MAKE_DIRECTORY "${WORK_DIR}")
file(REMOVE "${WORK_DIR}/pairwise.pict" "${WORK_DIR}/pairwise.tsv" "${WORK_DIR}/result.tsv" "${WORK_DIR}/orthogonal.tsv")

file(WRITE "${WORK_DIR}/pairwise.model" "factor\tOS\tmacOS\tLinux\nfactor\tMode\tfast\tsafe\nforbid\t1=2\t2=1\n")
execute_process(COMMAND "${HELPER}" prepare pairwise.model pairwise.pict
  WORKING_DIRECTORY "${WORK_DIR}" TIMEOUT 30 COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND "${PICT}" pairwise.pict /o:2
  WORKING_DIRECTORY "${WORK_DIR}" TIMEOUT 30 COMMAND_ERROR_IS_FATAL ANY
  OUTPUT_FILE "${WORK_DIR}/pairwise.tsv")
execute_process(COMMAND "${HELPER}" finalize pairwise.model pairwise.tsv result.tsv
  WORKING_DIRECTORY "${WORK_DIR}" TIMEOUT 30 COMMAND_ERROR_IS_FATAL ANY)
file(STRINGS "${WORK_DIR}/result.tsv" pairwise_rows)
list(SORT pairwise_rows)
if(NOT pairwise_rows STREQUAL "Linux\tsafe;OS\tMode;macOS\tfast;macOS\tsafe")
  message(FATAL_ERROR "Unexpected constrained PICT output: ${pairwise_rows}")
endif()

file(WRITE "${WORK_DIR}/orthogonal.model" "factor\tA\ta0\ta1\nfactor\tB\tb0\tb1\nfactor\tC\tc0\tc1\n")
execute_process(COMMAND "${HELPER}" orthogonal orthogonal.model "${CATALOG}" orthogonal.tsv
  WORKING_DIRECTORY "${WORK_DIR}" TIMEOUT 30 COMMAND_ERROR_IS_FATAL ANY)
file(STRINGS "${WORK_DIR}/orthogonal.tsv" orthogonal_rows)
list(LENGTH orthogonal_rows orthogonal_count)
list(GET orthogonal_rows 0 orthogonal_header)
if(NOT orthogonal_count EQUAL 5 OR NOT orthogonal_header STREQUAL "A\tB\tC")
  message(FATAL_ERROR "Expected a header and four L4 rows: ${orthogonal_rows}")
endif()
