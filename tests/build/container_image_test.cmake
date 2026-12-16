# Runtime-stage checks on an already built image. Skipped when there is none.
execute_process(
    COMMAND "${WEBV_DOCKER}" image inspect "${WEBV_IMAGE}"
    RESULT_VARIABLE result OUTPUT_QUIET ERROR_QUIET
)
if(NOT result EQUAL 0)
    message("SKIP: image ${WEBV_IMAGE} is not available")
    return()
endif()

function(run_in_image entrypoint)
    execute_process(
        COMMAND "${WEBV_DOCKER}" run --rm --network none
            --entrypoint "${entrypoint}" "${WEBV_IMAGE}" ${ARGN}
        RESULT_VARIABLE result
        OUTPUT_VARIABLE output
        ERROR_VARIABLE error
        TIMEOUT 60
    )
    if(NOT result EQUAL 0)
        message(FATAL_ERROR "${entrypoint} ${ARGN} failed: ${output}${error}")
    endif()
    string(STRIP "${output}" output)
    set(output "${output}" PARENT_SCOPE)
endfunction()

run_in_image(ldd /opt/webv/bin/webv)
if(output MATCHES "not found" OR NOT output MATCHES "libwebv_core\\.so => /opt/webv/")
    message(FATAL_ERROR "Unresolved runtime libraries:\n${output}")
endif()

run_in_image(id -u)
if(NOT output STREQUAL "10001")
    message(FATAL_ERROR "Image runs as uid ${output}, expected 10001")
endif()

run_in_image(stat -c "%U:%G" /var/lib/webv)
if(NOT output STREQUAL "webv:webv")
    message(FATAL_ERROR "/var/lib/webv is owned by ${output}")
endif()
