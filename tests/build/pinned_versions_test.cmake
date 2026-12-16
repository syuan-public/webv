# Values repeated across Dockerfile, docker-compose.yml, and vcpkg.json must agree.
file(READ "${WEBV_SOURCE_DIR}/Dockerfile" dockerfile)
file(READ "${WEBV_SOURCE_DIR}/docker-compose.yml" compose)
file(READ "${WEBV_SOURCE_DIR}/vcpkg.json" manifest)

function(capture out text regex what)
    if(NOT text MATCHES "${regex}")
        message(FATAL_ERROR "Could not find ${what}")
    endif()
    set(${out} "${CMAKE_MATCH_1}" PARENT_SCOPE)
endfunction()

function(expect_equal what left right)
    if(NOT left STREQUAL right)
        message(FATAL_ERROR "${what} differ: '${left}' vs '${right}'")
    endif()
endfunction()

capture(docker_commit "${dockerfile}" "ARG VCPKG_COMMIT=([0-9a-f]+)" "VCPKG_COMMIT in Dockerfile")
capture(compose_commit "${compose}" "VCPKG_COMMIT: *\"?([0-9a-f]+)" "VCPKG_COMMIT in compose")
string(JSON baseline GET "${manifest}" builtin-baseline)
expect_equal("vcpkg commit in Dockerfile and compose" "${docker_commit}" "${compose_commit}")
expect_equal("vcpkg commit in Dockerfile and vcpkg.json" "${docker_commit}" "${baseline}")
capture(docker_sha "${dockerfile}" "ARG VCPKG_SHA512=([0-9a-f]+)" "VCPKG_SHA512 in Dockerfile")
capture(compose_sha "${compose}" "VCPKG_SHA512: *\"?([0-9a-f]+)" "VCPKG_SHA512 in compose")
expect_equal("vcpkg source checksum in Dockerfile and compose" "${docker_sha}" "${compose_sha}")

capture(docker_ubuntu "${dockerfile}" "ARG UBUNTU_VERSION=([0-9.]+)" "UBUNTU_VERSION in Dockerfile")
capture(compose_ubuntu "${compose}" "UBUNTU_VERSION: *\"?([0-9.]+)" "UBUNTU_VERSION in compose")
expect_equal("Ubuntu versions" "${docker_ubuntu}" "${compose_ubuntu}")

# The image installs every manifest dependency except the test-only gtest.
capture(install_block "${dockerfile}"
    "vcpkg install --classic(([^\n]*\\\\\n)+)" "the vcpkg install command")
string(REGEX REPLACE "&&.*" "" install_block "${install_block}")
string(REGEX MATCHALL "\n +[a-z0-9][a-z0-9-]*" matches "\n${install_block}")
set(image_dependencies)
foreach(match IN LISTS matches)
    string(STRIP "${match}" name)
    list(APPEND image_dependencies "${name}")
endforeach()

set(manifest_dependencies)
string(JSON count LENGTH "${manifest}" dependencies)
math(EXPR last "${count} - 1")
foreach(index RANGE ${last})
    string(JSON name GET "${manifest}" dependencies ${index})
    list(APPEND manifest_dependencies "${name}")
endforeach()
list(REMOVE_ITEM manifest_dependencies gtest)

list(SORT image_dependencies)
list(SORT manifest_dependencies)
expect_equal("Dockerfile and vcpkg.json dependencies"
    "${image_dependencies}" "${manifest_dependencies}")
