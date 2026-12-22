# The already built image must serve its health route under the Compose hardening.
# Skipped when there is no image.
execute_process(
    COMMAND "${WEBV_DOCKER}" image inspect "${WEBV_IMAGE}"
    RESULT_VARIABLE result OUTPUT_QUIET ERROR_QUIET
)
if(NOT result EQUAL 0)
    message("SKIP: image ${WEBV_IMAGE} is not available")
    return()
endif()

execute_process(
    COMMAND "${WEBV_DOCKER}" run --detach --rm --network none
        --read-only --tmpfs /tmp --cap-drop ALL --security-opt no-new-privileges:true
        "${WEBV_IMAGE}"
    RESULT_VARIABLE result
    OUTPUT_VARIABLE container
    ERROR_VARIABLE error
    OUTPUT_STRIP_TRAILING_WHITESPACE
    TIMEOUT 60
)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "The container did not start: ${error}")
endif()

foreach(attempt RANGE 1 20)
    execute_process(
        COMMAND "${WEBV_DOCKER}" exec "${container}"
            curl --fail --silent --show-error http://127.0.0.1:7080/api/health
        RESULT_VARIABLE result
        OUTPUT_VARIABLE body
        ERROR_VARIABLE error
        TIMEOUT 15
    )
    if(result EQUAL 0)
        break()
    endif()
    execute_process(COMMAND "${CMAKE_COMMAND}" -E sleep 0.5)
endforeach()
execute_process(
    COMMAND "${WEBV_DOCKER}" rm --force "${container}"
    OUTPUT_QUIET ERROR_QUIET
)

if(NOT result EQUAL 0)
    message(FATAL_ERROR "The container never answered /api/health: ${error}")
endif()
string(JSON status ERROR_VARIABLE json_error GET "${body}" status)
if(NOT status STREQUAL "ok")
    message(FATAL_ERROR "Unexpected health response: ${body}")
endif()
