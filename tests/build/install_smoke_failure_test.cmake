# The install smoke test must fail, with a clear reason, on a bad install.
set(good
    "-DWEBV_BUILD_DIR=${WEBV_BUILD_DIR}"
    "-DWEBV_INSTALL_DIR=${WEBV_WORK_DIR}/prefix"
    "-DWEBV_CONFIG=${WEBV_CONFIG}"
    "-DWEBV_BINDIR=bin"
    "-DWEBV_LIBDIR=lib"
    "-DWEBV_EXECUTABLE_SUFFIX=${WEBV_EXECUTABLE_SUFFIX}"
    "-DWEBV_SHARED_LIBRARY_PREFIX=${WEBV_SHARED_LIBRARY_PREFIX}"
    "-DWEBV_SHARED_LIBRARY_SUFFIX=${WEBV_SHARED_LIBRARY_SUFFIX}"
)

function(expect_failure message_regex)
    # Later -D definitions override the good defaults.
    execute_process(
        COMMAND "${CMAKE_COMMAND}" ${good} ${ARGN} -P "${WEBV_SMOKE_SCRIPT}"
        RESULT_VARIABLE result
        OUTPUT_VARIABLE output
        ERROR_VARIABLE error
    )
    if(result EQUAL 0 OR NOT "${output}${error}" MATCHES "${message_regex}")
        message(FATAL_ERROR
            "Expected failure '${message_regex}' for ${ARGN}, got ${result}:\n${output}${error}")
    endif()
endfunction()

file(REMOVE_RECURSE "${WEBV_WORK_DIR}")
expect_failure("CMake install failed"
    "-DWEBV_BUILD_DIR=${WEBV_WORK_DIR}/no-build"
    "-DWEBV_INSTALL_DIR=${WEBV_WORK_DIR}/no-build/prefix")

# A directory outside the build tree, or the build tree itself, is never deleted.
set(outside "${WEBV_WORK_DIR}/outside")
file(WRITE "${outside}/keep" "keep")
foreach(install_dir "${outside}" "${WEBV_WORK_DIR}/build/../outside" "${WEBV_WORK_DIR}/build")
    expect_failure("outside the build tree"
        "-DWEBV_BUILD_DIR=${WEBV_WORK_DIR}/build"
        "-DWEBV_INSTALL_DIR=${install_dir}")
endforeach()
if(NOT EXISTS "${outside}/keep")
    message(FATAL_ERROR "The smoke test deleted a directory outside the build tree")
endif()
# Not on Windows, where webv_core is installed in BINDIR and LIBDIR is not used.
if(NOT WIN32)
    expect_failure("Missing staged artifact" "-DWEBV_LIBDIR=wrong-lib")
endif()
expect_failure("Missing staged artifact" "-DWEBV_BINDIR=wrong-bin")
file(REMOVE_RECURSE "${WEBV_WORK_DIR}")
