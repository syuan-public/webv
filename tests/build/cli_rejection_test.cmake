# Unknown options and bad option values stop webv before it serves anything.
function(expect_rejected message)
    execute_process(
        COMMAND "${WEBV_EXECUTABLE}" ${ARGN}
        RESULT_VARIABLE result
        OUTPUT_VARIABLE output
        ERROR_VARIABLE error
        TIMEOUT 15
    )
    string(FIND "${error}" "${message}" position)
    if(NOT result EQUAL 1 OR position EQUAL -1)
        message(FATAL_ERROR
            "Expected `${ARGN}` to be rejected with '${message}' (${result}):\n${output}${error}")
    endif()
endfunction()

# A typo, a stray argument, and the unsupported `=` form.
expect_rejected("unknown option: --prot" --prot 7311)
expect_rejected("unknown option: extra" extra)
expect_rejected("unknown option: --port=7311" --port=7311)

# An earlier --version or --help does not hide a later unknown option.
expect_rejected("unknown option: --nope" --version --nope)
expect_rejected("unknown option: --nope" --help --nope)

expect_rejected("--bind requires a value" --bind)
expect_rejected("--port requires a value" --port)
expect_rejected("--port requires a value" --port --no-browser)
expect_rejected("--resource-root requires a value" --resource-root)
expect_rejected("--resource-root requires a value" --resource-root --no-browser)
foreach(port -1 65536 abc 80x)
    expect_rejected("--port must be a number from 0 to 65535" --port ${port})
endforeach()

# Every supported option is accepted together.
execute_process(
    COMMAND "${WEBV_EXECUTABLE}" --bind 127.0.0.1 --port 65535 --no-browser
        --public-base-url http://127.0.0.1:7080 --resource-root resources/dev --version
    RESULT_VARIABLE result
    OUTPUT_VARIABLE output
    ERROR_VARIABLE error
    TIMEOUT 15
)
if(NOT result EQUAL 0 OR NOT output MATCHES "^webv [^\n]+\n$")
    message(FATAL_ERROR "Valid options were rejected (${result}):\n${output}${error}")
endif()
