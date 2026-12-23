if(NOT DEFINED COVERAGE_FILE OR NOT EXISTS "${COVERAGE_FILE}")
    message(FATAL_ERROR "Coverage report was not generated: ${COVERAGE_FILE}")
endif()

if(NOT DEFINED MINIMUM_LINE_RATE)
    set(MINIMUM_LINE_RATE 0.90)
endif()

file(READ "${COVERAGE_FILE}" COVERAGE_XML)
string(REGEX MATCH "line-rate=\"([0-9]+(\\.[0-9]+)?)\"" _ "${COVERAGE_XML}")

if(NOT CMAKE_MATCH_1)
    message(FATAL_ERROR "Coverage report does not contain a line-rate attribute.")
endif()

set(ACTUAL_LINE_RATE "${CMAKE_MATCH_1}")
string(REGEX MATCH "lines-valid=\"([0-9]+)\"" _ "${COVERAGE_XML}")
set(VALID_LINES "${CMAKE_MATCH_1}")

if(NOT VALID_LINES OR VALID_LINES EQUAL 0)
    message(FATAL_ERROR "Coverage report contains no instrumented lines.")
endif()

if(ACTUAL_LINE_RATE LESS MINIMUM_LINE_RATE)
    message(FATAL_ERROR
        "Line coverage ${ACTUAL_LINE_RATE} is below the required "
        "${MINIMUM_LINE_RATE}.")
endif()

message(STATUS
    "Line coverage ${ACTUAL_LINE_RATE} meets the required "
    "${MINIMUM_LINE_RATE}.")
