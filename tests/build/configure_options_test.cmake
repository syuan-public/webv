# Each CMake option must have its documented effect at configure time.
function(configure name)
    set(dir "${WEBV_WORK_DIR}/${name}")
    execute_process(
        COMMAND "${CMAKE_COMMAND}" -S "${WEBV_SOURCE_DIR}" -B "${dir}" -G Ninja
            "-DCMAKE_MAKE_PROGRAM=${WEBV_MAKE_PROGRAM}"
            "-DCMAKE_CXX_COMPILER=${WEBV_CXX_COMPILER}"
            "-DCMAKE_PREFIX_PATH=${WEBV_PREFIX_PATH}"
            "-DCMAKE_TOOLCHAIN_FILE=${WEBV_TOOLCHAIN_FILE}"
            -DVCPKG_MANIFEST_MODE=OFF
            ${ARGN}
        RESULT_VARIABLE result
        OUTPUT_VARIABLE output
        ERROR_VARIABLE error
    )
    set(result "${result}" PARENT_SCOPE)
    set(output "${output}${error}" PARENT_SCOPE)
    set(commands "")
    if(EXISTS "${dir}/compile_commands.json")
        file(READ "${dir}/compile_commands.json" commands)
    endif()
    set(commands "${commands}" PARENT_SCOPE)
endfunction()

macro(expect_success)
    if(NOT result EQUAL 0)
        message(FATAL_ERROR "Configure failed:\n${output}")
    endif()
endmacro()

macro(expect_flag flag)
    string(FIND "${commands}" " ${flag} " position)
    if(position EQUAL -1)
        message(FATAL_ERROR "Missing compile flag ${flag}")
    endif()
endmacro()

macro(reject_flag flag)
    string(FIND "${commands}" " ${flag} " position)
    if(NOT position EQUAL -1)
        message(FATAL_ERROR "Unexpected compile flag ${flag}")
    endif()
endmacro()

file(REMOVE_RECURSE "${WEBV_WORK_DIR}")

configure(defaults)
expect_success()
foreach(flag -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow)
    expect_flag(${flag})
endforeach()
reject_flag(-Werror)
reject_flag(--coverage)

configure(werror -DWEBV_WARNINGS_AS_ERRORS=ON)
expect_success()
expect_flag(-Werror)

configure(sanitizers -DWEBV_ENABLE_ASAN=ON -DWEBV_ENABLE_UBSAN=ON)
expect_success()
expect_flag("-fsanitize=address,undefined")
expect_flag(-fno-omit-frame-pointer)
# Without this, UBSan prints its findings but the tests still pass.
expect_flag(-fno-sanitize-recover=undefined)

configure(coverage -DWEBV_ENABLE_COVERAGE=ON)
expect_success()
expect_flag(--coverage)

configure(no-tests -DBUILD_TESTING=OFF)
expect_success()
if(commands MATCHES "shared_library_test")
    message(FATAL_ERROR "BUILD_TESTING=OFF still compiles tests")
endif()

# This suite runs on Linux, where the MSVC analyzer never exists.
configure(msvc-analyze -DWEBV_ENABLE_MSVC_ANALYZE=ON)
if(result EQUAL 0 OR NOT output MATCHES "WEBV_ENABLE_MSVC_ANALYZE requires MSVC")
    message(FATAL_ERROR "The MSVC analyzer was accepted without MSVC:\n${output}")
endif()

# A requested but missing analyzer must stop configuration. Ignore the program
# directories so the result does not depend on what this host has installed.
set(program_dirs "$ENV{PATH}")
string(REPLACE ":" ";" program_dirs "${program_dirs}")
list(APPEND program_dirs /usr/local/bin /usr/bin /bin /usr/local/sbin /usr/sbin /sbin)
list(REMOVE_DUPLICATES program_dirs)
string(REPLACE ";" "\\;" program_dirs "${program_dirs}")
foreach(tool CLANG_TIDY CPPCHECK)
    configure(missing-${tool}
        -DWEBV_ENABLE_${tool}=ON
        "-DCMAKE_IGNORE_PATH=${program_dirs}"
        "-DPKG_CONFIG_EXECUTABLE=${WEBV_PKG_CONFIG}"
    )
    if(result EQUAL 0 OR NOT output MATCHES "WEBV_ENABLE_${tool} is ON")
        message(FATAL_ERROR "Missing ${tool} did not stop configuration:\n${output}")
    endif()
endforeach()

file(REMOVE_RECURSE "${WEBV_WORK_DIR}")
