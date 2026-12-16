# prepare-vcpkg.sh, run offline with stub curl, sha512sum, and tar.
set(stubs "${WEBV_WORK_DIR}/stubs")
file(REMOVE_RECURSE "${WEBV_WORK_DIR}")

file(WRITE "${stubs}/curl" [=[#!/bin/sh
url= out=
while [ $# -gt 0 ]; do
    case $1 in
        --output) out=$2; shift ;;
        https://*) url=$1 ;;
    esac
    shift
done
echo "$url" >> "$STUB_LOG"
case $url in
    https://api.github.com/*) [ "$STUB_FAIL" = api ] && exit 22 ;;
    */vcpkg/tar.gz/*) [ "$STUB_FAIL" = download ] && exit 22 ;;
esac
if [ -n "$out" ]; then echo stub > "$out"; fi
]=])
file(WRITE "${stubs}/sha512sum" [=[#!/bin/sh
read -r expected file
case $STUB_FAIL in
    checksum) exit 1 ;;
    source) [ "$expected" != sourcesum ] ;;
esac
]=])
file(WRITE "${stubs}/tar" [=[#!/bin/sh
echo extracted >> "$STUB_LOG"
]=])
file(CHMOD "${stubs}/curl" "${stubs}/sha512sum" "${stubs}/tar"
    PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE)

function(run_script mode)
    set(log "${WEBV_WORK_DIR}/${mode}.log")
    execute_process(
        COMMAND "${CMAKE_COMMAND}" -E env
            "PATH=${stubs}:$ENV{PATH}"
            "VCPKG_ROOT=${WEBV_WORK_DIR}/${mode}"
            "STUB_LOG=${log}"
            "STUB_FAIL=${mode}"
            sh "${WEBV_SOURCE_DIR}/cmake/docker/prepare-vcpkg.sh" abc123 sourcesum
        RESULT_VARIABLE result
        TIMEOUT 60
    )
    file(READ "${log}" requests)
    set(result "${result}" PARENT_SCOPE)
    set(requests "${requests}" PARENT_SCOPE)
endfunction()

run_script(none)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "Script failed with working downloads: ${result}")
endif()
if(NOT requests MATCHES "vcpkg/tar.gz/abc123")
    message(FATAL_ERROR "Requested commit was not downloaded:\n${requests}")
endif()
if(NOT requests MATCHES "extracted")
    message(FATAL_ERROR "The vcpkg source was not extracted")
endif()
if(requests MATCHES "releases/download")
    message(FATAL_ERROR "Browser fallback used although the API worked")
endif()

run_script(api)
if(NOT result EQUAL 0 OR NOT requests MATCHES "releases/download")
    message(FATAL_ERROR "API failure did not fall back to the browser URL")
endif()

run_script(checksum)
if(result EQUAL 0)
    message(FATAL_ERROR "A checksum mismatch did not stop the script")
endif()

# Neither a tampered nor a failed source download may be extracted.
foreach(mode source download)
    run_script(${mode})
    if(result EQUAL 0 OR requests MATCHES "extracted")
        message(FATAL_ERROR
            "Bad vcpkg source (${mode}) was not rejected: ${result}\n${requests}")
    endif()
endforeach()

file(REMOVE_RECURSE "${WEBV_WORK_DIR}")
