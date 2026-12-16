# webv_core must export its public API and nothing else (hidden visibility).
# Add new public functions to the expected list deliberately.
set(expected "webv::core::version()")

execute_process(
    COMMAND "${WEBV_NM}" -D --defined-only -C "${WEBV_CORE_LIBRARY}"
    RESULT_VARIABLE result
    OUTPUT_VARIABLE output
    ERROR_VARIABLE error
)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "nm failed: ${error}")
endif()

string(REGEX MATCHALL "[^\n]+" lines "${output}")
set(actual)
foreach(line IN LISTS lines)
    string(REGEX REPLACE "^[0-9a-f]* *[A-Za-z] " "" symbol "${line}")
    list(APPEND actual "${symbol}")
endforeach()
list(SORT actual)

if(NOT actual STREQUAL expected)
    message(FATAL_ERROR
        "Unexpected exports.\n  expected: ${expected}\n  actual:   ${actual}")
endif()
