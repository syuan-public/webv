# The resolved Compose service must stay loopback-only and hardened.
unset(ENV{WEBV_PORT})
execute_process(
    COMMAND "${WEBV_DOCKER}" compose
        --project-directory "${WEBV_SOURCE_DIR}"
        -f "${WEBV_SOURCE_DIR}/docker-compose.yml"
        config --format json
    RESULT_VARIABLE result
    OUTPUT_VARIABLE config
    ERROR_VARIABLE error
)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "docker compose config failed: ${error}")
endif()

function(expect expected)
    string(JSON actual ERROR_VARIABLE error GET "${config}" services backend ${ARGN})
    if(error OR NOT actual STREQUAL expected)
        message(FATAL_ERROR "backend ${ARGN}: expected '${expected}', got '${actual}'")
    endif()
endfunction()

string(JSON port_count LENGTH "${config}" services backend ports)
if(NOT port_count EQUAL 1)
    message(FATAL_ERROR "Expected exactly one published port, got ${port_count}")
endif()
expect("127.0.0.1" ports 0 host_ip)
expect("7080" ports 0 published)
expect("7080" ports 0 target)
expect("ON" read_only)
expect("ALL" cap_drop 0)
expect("no-new-privileges:true" security_opt 0)
expect("/var/lib/webv" environment XDG_DATA_HOME)
expect("webv-data" volumes 0 source)
expect("/var/lib/webv" volumes 0 target)
