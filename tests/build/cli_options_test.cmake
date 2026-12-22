# Command line behavior of the built webv executable.
function(run_webv)
    execute_process(
        COMMAND "${WEBV_EXECUTABLE}" ${ARGN}
        RESULT_VARIABLE result
        OUTPUT_VARIABLE output
        ERROR_VARIABLE error
        TIMEOUT 15
    )
    set(result "${result}" PARENT_SCOPE)
    set(output "${output}" PARENT_SCOPE)
    set(error "${error}" PARENT_SCOPE)
endfunction()

run_webv(--help)
if(NOT result EQUAL 0 OR NOT output MATCHES "--public-base-url <url>")
    message(FATAL_ERROR "--help does not list --public-base-url:\n${output}")
endif()

if(NOT output MATCHES "--resource-root <dir>")
    message(FATAL_ERROR "--help does not list --resource-root:\n${output}")
endif()

# The value is consumed, so one that looks like an option is not acted on.
run_webv(--public-base-url http://127.0.0.1:7080 --help)
if(NOT result EQUAL 0 OR NOT output MATCHES "^Usage:")
    message(FATAL_ERROR "A value broke later options (${result}):\n${output}${error}")
endif()

# A missing value is a readable error: at the end, before an option, or empty.
foreach(case "none" "--version" "empty")
    if(case STREQUAL "none")
        run_webv(--public-base-url)
    elseif(case STREQUAL "empty")
        # Not run_webv: expanding ${ARGN} drops an empty argument.
        execute_process(
            COMMAND "${WEBV_EXECUTABLE}" --public-base-url ""
            RESULT_VARIABLE result
            OUTPUT_VARIABLE output
            ERROR_VARIABLE error
            TIMEOUT 15
        )
    else()
        run_webv(--public-base-url "${case}")
    endif()
    if(result EQUAL 0 OR NOT error MATCHES "--public-base-url requires a value")
        message(FATAL_ERROR
            "Missing value (${case}) was accepted (${result}):\n${output}${error}")
    endif()
endforeach()
