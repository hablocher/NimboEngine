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

function(nimbo_rate_to_micros INPUT_RATE OUT_VAR)
    set(RATE_STR "${INPUT_RATE}")
    string(REGEX MATCH "^([0-9]+)(\\.([0-9]+))?$" _ "${RATE_STR}")
    if(NOT CMAKE_MATCH_1 AND NOT "${CMAKE_MATCH_1}" STREQUAL "0")
        message(FATAL_ERROR "Invalid coverage rate value: ${RATE_STR}")
    endif()
    set(INT_PART "${CMAKE_MATCH_1}")
    set(FRAC_PART "${CMAKE_MATCH_3}")
    while(TRUE)
        string(LENGTH "${FRAC_PART}" FRAC_LEN)
        if(FRAC_LEN GREATER_EQUAL 6)
            break()
        endif()
        set(FRAC_PART "${FRAC_PART}0")
    endwhile()
    string(SUBSTRING "${FRAC_PART}" 0 6 FRAC_PART)
    string(REGEX REPLACE "^0+([0-9]+)$" "\\1" FRAC_PART "${FRAC_PART}")
    if(FRAC_PART STREQUAL "")
        set(FRAC_PART "0")
    endif()
    math(EXPR RESULT "${INT_PART} * 1000000 + ${FRAC_PART}")
    set(${OUT_VAR} "${RESULT}" PARENT_SCOPE)
endfunction()

nimbo_rate_to_micros("${ACTUAL_LINE_RATE}" ACTUAL_MICROS)
nimbo_rate_to_micros("${MINIMUM_LINE_RATE}" MINIMUM_MICROS)

if(ACTUAL_MICROS LESS MINIMUM_MICROS)
    message(FATAL_ERROR
        "Line coverage ${ACTUAL_LINE_RATE} is below the required "
        "${MINIMUM_LINE_RATE}.")
endif()

message(STATUS
    "Line coverage ${ACTUAL_LINE_RATE} meets the required "
    "${MINIMUM_LINE_RATE}.")
