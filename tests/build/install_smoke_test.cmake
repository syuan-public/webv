foreach(required_variable
        WEBV_BUILD_DIR
        WEBV_INSTALL_DIR
        WEBV_CONFIG
        WEBV_BINDIR
        WEBV_LIBDIR
        WEBV_EXECUTABLE_SUFFIX
        WEBV_SHARED_LIBRARY_PREFIX
        WEBV_SHARED_LIBRARY_SUFFIX)
    if(NOT DEFINED ${required_variable})
        message(FATAL_ERROR "Missing required variable: ${required_variable}")
    endif()
endforeach()

set(webv_executable
    "${WEBV_INSTALL_DIR}/${WEBV_BINDIR}/webv${WEBV_EXECUTABLE_SUFFIX}")
if(WIN32)
    set(webv_core_dir "${WEBV_BINDIR}")
else()
    set(webv_core_dir "${WEBV_LIBDIR}")
endif()
set(webv_core_library
    "${WEBV_INSTALL_DIR}/${webv_core_dir}/"
    "${WEBV_SHARED_LIBRARY_PREFIX}webv_core${WEBV_SHARED_LIBRARY_SUFFIX}")
string(JOIN "" webv_core_library ${webv_core_library})

# Refuse to delete anything that is not strictly inside the build tree.
file(REAL_PATH "${WEBV_BUILD_DIR}" build_dir)
file(REAL_PATH "${WEBV_INSTALL_DIR}" install_dir)
cmake_path(IS_PREFIX build_dir "${install_dir}" NORMALIZE inside_build_dir)
if(NOT inside_build_dir OR build_dir STREQUAL install_dir)
    message(FATAL_ERROR
        "Refusing to remove an install directory outside the build tree: ${WEBV_INSTALL_DIR}")
endif()

file(REMOVE_RECURSE "${WEBV_INSTALL_DIR}")
execute_process(
    COMMAND "${CMAKE_COMMAND}" --install "${WEBV_BUILD_DIR}"
        --prefix "${WEBV_INSTALL_DIR}"
        --config "${WEBV_CONFIG}"
    RESULT_VARIABLE install_result
    OUTPUT_VARIABLE install_output
    ERROR_VARIABLE install_error
)
if(NOT install_result EQUAL 0)
    message(FATAL_ERROR
        "CMake install failed with ${install_result}:\n${install_output}${install_error}")
endif()

foreach(staged_artifact "${webv_executable}" "${webv_core_library}")
    if(NOT EXISTS "${staged_artifact}")
        message(FATAL_ERROR "Missing staged artifact: ${staged_artifact}")
    endif()
endforeach()

execute_process(
    COMMAND "${webv_executable}" --version
    RESULT_VARIABLE run_result
    OUTPUT_VARIABLE run_output
    ERROR_VARIABLE run_error
    TIMEOUT 15
)
if(NOT run_result EQUAL 0)
    message(FATAL_ERROR
        "Staged executable failed with ${run_result}:\n${run_output}${run_error}")
endif()
string(STRIP "${run_output}" stripped_run_output)
set(suffix "-dev")
if(WEBV_CONFIG MATCHES "^(Release|RelWithDebInfo|MinSizeRel)$")
    set(suffix "")
endif()
if(NOT stripped_run_output MATCHES "^webv [0-9]+\\.[0-9]+\\.[0-9]+${suffix}$")
    message(FATAL_ERROR "Unexpected staged executable output: ${run_output}")
endif()
