cmake_minimum_required(VERSION 3.25)

if(POLICY CMP0141)
    cmake_policy(SET CMP0141 NEW)
endif()

project(webv VERSION 0.1.0 LANGUAGES CXX)

include(CTest)
include(GenerateExportHeader)
include(GoogleTest)
include(GNUInstallDirs)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(MSVC)
    string(REGEX REPLACE "(^| )/W[0-4]( |$)" " " CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
endif()

option(WEBV_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
option(WEBV_ENABLE_CLANG_TIDY "Run clang-tidy while compiling" OFF)
option(WEBV_ENABLE_CPPCHECK "Run cppcheck while compiling" OFF)
option(WEBV_ENABLE_MSVC_ANALYZE "Run the MSVC code analyzer while compiling" OFF)
option(WEBV_ENABLE_ASAN "Enable AddressSanitizer" OFF)
option(WEBV_ENABLE_UBSAN "Enable UndefinedBehaviorSanitizer (GCC/Clang)" OFF)
option(WEBV_ENABLE_COVERAGE "Enable GCC/Clang coverage instrumentation" OFF)

find_package(httplib CONFIG QUIET)
find_package(nlohmann_json CONFIG REQUIRED)
find_package(CURL CONFIG QUIET)
find_package(utf8proc CONFIG QUIET)

if(NOT CURL_FOUND)
    find_package(CURL MODULE REQUIRED)
endif()

if(NOT httplib_FOUND OR NOT utf8proc_FOUND)
    find_package(PkgConfig REQUIRED)
endif()

if(NOT httplib_FOUND)
    pkg_check_modules(HTTPLIB REQUIRED IMPORTED_TARGET cpp-httplib)
    add_library(httplib::httplib ALIAS PkgConfig::HTTPLIB)
endif()

if(NOT utf8proc_FOUND)
    pkg_check_modules(UTF8PROC REQUIRED IMPORTED_TARGET libutf8proc)
    add_library(utf8proc::utf8proc ALIAS PkgConfig::UTF8PROC)
endif()

add_library(webv_project_options INTERFACE)
target_compile_features(webv_project_options INTERFACE cxx_std_20)

function(webv_apply_warnings target)
    if(MSVC)
        set(warnings /W4 /permissive- /utf-8 /Zc:__cplusplus)
        if(WEBV_WARNINGS_AS_ERRORS)
            list(APPEND warnings /WX)
        endif()
    else()
        set(warnings
            -Wall
            -Wextra
            -Wpedantic
            -Wconversion
            -Wsign-conversion
            -Wshadow
            -Wformat=2
            -Wundef
        )
        if(WEBV_WARNINGS_AS_ERRORS)
            list(APPEND warnings -Werror)
        endif()
    endif()

    target_compile_options(${target} PRIVATE ${warnings})
endfunction()

function(webv_configure_target target)
    target_compile_features(${target} PRIVATE cxx_std_20)
    target_link_libraries(${target} PRIVATE webv_project_options)
    webv_apply_warnings(${target})

    if(WEBV_ENABLE_CLANG_TIDY)
        set_target_properties(${target} PROPERTIES
            CXX_CLANG_TIDY "${WEBV_CLANG_TIDY_COMMAND}"
        )
    endif()

    if(WEBV_ENABLE_CPPCHECK)
        set_target_properties(${target} PROPERTIES
            CXX_CPPCHECK "${WEBV_CPPCHECK_COMMAND}"
        )
    endif()
endfunction()

function(webv_copy_runtime_dependencies target)
    if(WIN32)
        add_custom_command(TARGET ${target} POST_BUILD
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                "$<TARGET_RUNTIME_DLLS:${target}>"
                "$<TARGET_FILE_DIR:${target}>"
            COMMAND_EXPAND_LISTS
            VERBATIM
        )
    endif()
endfunction()

if(WEBV_ENABLE_CLANG_TIDY)
    find_program(WEBV_CLANG_TIDY_EXECUTABLE NAMES clang-tidy clang-tidy.exe)
    if(NOT WEBV_CLANG_TIDY_EXECUTABLE)
        message(FATAL_ERROR "WEBV_ENABLE_CLANG_TIDY is ON, but clang-tidy was not found")
    endif()
    set(WEBV_CLANG_TIDY_COMMAND "${WEBV_CLANG_TIDY_EXECUTABLE}")
endif()

if(WEBV_ENABLE_CPPCHECK)
    find_program(WEBV_CPPCHECK_EXECUTABLE NAMES cppcheck cppcheck.exe)
    if(NOT WEBV_CPPCHECK_EXECUTABLE)
        message(FATAL_ERROR "WEBV_ENABLE_CPPCHECK is ON, but cppcheck was not found")
    endif()
    set(WEBV_CPPCHECK_COMMAND
        "${WEBV_CPPCHECK_EXECUTABLE}"
        --enable=warning,performance,portability
        --library=googletest
        --error-exitcode=1
        --inline-suppr
        --suppress=missingIncludeSystem
    )
endif()

if(WEBV_ENABLE_MSVC_ANALYZE)
    if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
        message(FATAL_ERROR "WEBV_ENABLE_MSVC_ANALYZE requires MSVC (cl.exe)")
    endif()
    target_compile_options(webv_project_options INTERFACE /analyze /analyze:external-)
endif()

if(WEBV_ENABLE_ASAN OR WEBV_ENABLE_UBSAN)
    if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
        if(WEBV_ENABLE_UBSAN)
            message(FATAL_ERROR
                "WEBV_ENABLE_UBSAN is not supported by MSVC; use clang-cl, Clang, or GCC")
        endif()
        # cl rejects the runtime checks of CMake's Debug flags together with ASan.
        string(REGEX REPLACE "/RTC[^ ]*" "" CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG}")
        # The ASan runtime DLL is next to cl.exe; `cmake --install` must find it.
        get_filename_component(webv_compiler_dir "${CMAKE_CXX_COMPILER}" DIRECTORY)
        set(webv_runtime_search_dirs DIRECTORIES "${webv_compiler_dir}")
        target_compile_options(webv_project_options INTERFACE /fsanitize=address)
        target_link_options(webv_project_options INTERFACE /fsanitize=address)
    elseif(MSVC)
        # clang-cl. Trap mode needs no UBSan runtime library, which does not
        # support the debug CRT: a violation ends the process.
        if(WEBV_ENABLE_ASAN)
            message(FATAL_ERROR "WEBV_ENABLE_ASAN is not supported with clang-cl; use cl")
        endif()
        target_compile_options(webv_project_options INTERFACE
            -fsanitize=undefined
            -fsanitize-trap=undefined
            "-fsanitize-ignorelist=${CMAKE_CURRENT_SOURCE_DIR}/cmake/ubsan-ignorelist.txt"
        )
    else()
        set(webv_sanitizers)
        if(WEBV_ENABLE_ASAN)
            list(APPEND webv_sanitizers address)
        endif()
        if(WEBV_ENABLE_UBSAN)
            list(APPEND webv_sanitizers undefined)
        endif()
        list(JOIN webv_sanitizers "," webv_sanitizer_list)
        target_compile_options(webv_project_options INTERFACE
            -fsanitize=${webv_sanitizer_list}
            -fno-omit-frame-pointer
            # By default UBSan prints a finding and continues, so tests pass.
            $<$<BOOL:${WEBV_ENABLE_UBSAN}>:-fno-sanitize-recover=undefined>
        )
        target_link_options(webv_project_options INTERFACE
            -fsanitize=${webv_sanitizer_list}
        )
    endif()
endif()

if(WEBV_ENABLE_COVERAGE)
    if(MSVC)
        message(FATAL_ERROR "WEBV_ENABLE_COVERAGE requires GCC or Clang and gcovr")
    endif()
    target_compile_options(webv_project_options INTERFACE --coverage -O0 -g)
    target_link_options(webv_project_options INTERFACE --coverage)

    find_program(WEBV_GCOVR_EXECUTABLE NAMES gcovr gcovr.exe)
    if(WEBV_GCOVR_EXECUTABLE)
        add_custom_target(coverage
            COMMAND "${CMAKE_COMMAND}" -E rm -rf "${CMAKE_BINARY_DIR}/coverage"
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_BINARY_DIR}/coverage"
            COMMAND "${WEBV_GCOVR_EXECUTABLE}"
                --root "${CMAKE_SOURCE_DIR}"
                --filter "${CMAKE_SOURCE_DIR}/src"
                --xml-pretty
                --xml "${CMAKE_BINARY_DIR}/coverage/coverage.xml"
                --html-details "${CMAKE_BINARY_DIR}/coverage/index.html"
                --print-summary
            WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
            COMMENT "Generating Cobertura XML and HTML coverage reports"
            USES_TERMINAL
            VERBATIM
        )
    else()
        message(WARNING "WEBV_ENABLE_COVERAGE is ON, but gcovr was not found; the coverage target was not created")
    endif()
endif()

add_library(webv_core SHARED
    src/api/cli_options.cpp
    src/api/cli_options.hpp
    src/api/health.cpp
    src/api/health.hpp
    src/api/http_server.cpp
    src/api/http_server.hpp
    src/core/version.cpp
    src/core/version.hpp
    src/infrastructure/static_resources.cpp
    src/infrastructure/static_resources.hpp
)

set_target_properties(webv_core PROPERTIES
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN YES
    WINDOWS_EXPORT_ALL_SYMBOLS OFF
)

generate_export_header(webv_core
    EXPORT_FILE_NAME "${CMAKE_CURRENT_BINARY_DIR}/generated/webv/core/export.h"
    EXPORT_MACRO_NAME WEBV_CORE_EXPORT
    NO_EXPORT_MACRO_NAME WEBV_CORE_NO_EXPORT
)

target_compile_definitions(webv_core PRIVATE
    WEBV_VERSION_STRING=\"${PROJECT_VERSION}$<$<NOT:$<CONFIG:Release,RelWithDebInfo,MinSizeRel>>:-dev>\"
)

target_include_directories(webv_core
    PUBLIC
        "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src>"
        "$<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/generated>"
)

target_link_libraries(webv_core
    PRIVATE
        httplib::httplib
        nlohmann_json::nlohmann_json
        CURL::libcurl
        utf8proc::utf8proc
)

webv_configure_target(webv_core)
webv_copy_runtime_dependencies(webv_core)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(webv_core_map "${CMAKE_CURRENT_SOURCE_DIR}/cmake/webv_core.map")
    target_link_options(webv_core PRIVATE "LINKER:--version-script=${webv_core_map}")
    set_target_properties(webv_core PROPERTIES LINK_DEPENDS "${webv_core_map}")
endif()

get_target_property(webv_core_type webv_core TYPE)
if(NOT webv_core_type STREQUAL "SHARED_LIBRARY")
    message(FATAL_ERROR "webv_core must be a SHARED library, got: ${webv_core_type}")
endif()

add_executable(webv src/main.cpp)
target_link_libraries(webv PRIVATE webv_core)
webv_configure_target(webv)

if(APPLE)
    set_target_properties(webv PROPERTIES
        INSTALL_RPATH "@loader_path/../${CMAKE_INSTALL_LIBDIR}"
    )
elseif(UNIX)
    set_target_properties(webv PROPERTIES
        INSTALL_RPATH "$ORIGIN/../${CMAKE_INSTALL_LIBDIR}"
    )
endif()

install(TARGETS webv_core
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
)

if(WIN32)
    install(TARGETS webv
        RUNTIME_DEPENDENCIES
            ${webv_runtime_search_dirs}
            PRE_EXCLUDE_REGEXES
                "api-ms-.*"
                "ext-ms-.*"
            POST_EXCLUDE_REGEXES
                ".*[Aa]zure[Aa]ttest.*"
                ".*wpaxholder.*"
                ".*[Ww]indows.*[Ss]ystem32.*"
        RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    )
else()
    install(TARGETS webv
        RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    )
endif()

install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/resources/web/"
    DESTINATION "${CMAKE_INSTALL_DATADIR}/webv/web"
    OPTIONAL
)

if(BUILD_TESTING)
    find_package(GTest CONFIG REQUIRED)

    add_executable(webv_tests
        tests/build/shared_library_test.cpp
        tests/integration/health_route_test.cpp
        tests/integration/static_page_test.cpp
        tests/integration/static_resources_test.cpp
        tests/unit/cli_options_test.cpp
    )

    target_compile_definitions(webv_tests PRIVATE
        WEBV_DEV_RESOURCE_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/resources/dev"
    )

    target_link_libraries(webv_tests
        PRIVATE
            webv_core
            GTest::gtest_main
            httplib::httplib
            nlohmann_json::nlohmann_json
    )
    webv_configure_target(webv_tests)
    if(WEBV_ENABLE_MSVC_ANALYZE)
        # C6326, a comparison of two constants: every GoogleTest assertion has one.
        target_compile_options(webv_tests PRIVATE /wd6326)
    endif()
    webv_copy_runtime_dependencies(webv_tests)

    # Tests that run the webv executable; the launcher covers Windows and Linux.
    if(WIN32 OR CMAKE_SYSTEM_NAME STREQUAL "Linux")
        target_sources(webv_tests PRIVATE
            tests/integration/webv_process.hpp
            tests/integration/webv_process_test.cpp
        )
        target_include_directories(webv_tests PRIVATE tests)
        target_compile_definitions(webv_tests PRIVATE
            WEBV_EXECUTABLE_PATH="$<TARGET_FILE:webv>"
        )
        # Building webv_tests also builds webv. Depending at the link step, not
        # with add_dependencies, lets test sources compile in parallel with webv.
        set_property(TARGET webv_tests APPEND PROPERTY
            LINK_DEPENDS "$<TARGET_FILE:webv>"
        )
    endif()

    # Windows creates symbolic links only in Developer Mode or as administrator.
    # Without that, leave the link tests out: Test Explorer shows a skip as a failure.
    set(webv_test_filter)
    if(WIN32)
        string(RANDOM LENGTH 12 webv_link_suffix)
        # The tests create their links in the temporary directory too.
        file(TO_CMAKE_PATH "$ENV{TMP}/webv-link-${webv_link_suffix}" webv_link_probe)
        file(CREATE_LINK "${CMAKE_CURRENT_LIST_FILE}" "${webv_link_probe}"
            RESULT webv_link_result
            SYMBOLIC
        )
        if(webv_link_result STREQUAL "0")
            file(REMOVE "${webv_link_probe}")
        else()
            message(STATUS "Leaving out the symbolic link tests: ${webv_link_result}")
            set(webv_test_filter TEST_FILTER "-StaticResourcesOnDisk.*Link*")
        endif()
    endif()

    gtest_discover_tests(webv_tests
        TEST_PREFIX "webv."
        ${webv_test_filter}
        DISCOVERY_MODE PRE_TEST
    )

    add_test(NAME webv.install.smoke
        COMMAND "${CMAKE_COMMAND}"
            "-DWEBV_BUILD_DIR=${CMAKE_BINARY_DIR}"
            "-DWEBV_INSTALL_DIR=${CMAKE_BINARY_DIR}/test-install"
            "-DWEBV_CONFIG=$<CONFIG>"
            "-DWEBV_BINDIR=${CMAKE_INSTALL_BINDIR}"
            "-DWEBV_LIBDIR=${CMAKE_INSTALL_LIBDIR}"
            "-DWEBV_EXECUTABLE_SUFFIX=${CMAKE_EXECUTABLE_SUFFIX}"
            "-DWEBV_SHARED_LIBRARY_PREFIX=${CMAKE_SHARED_LIBRARY_PREFIX}"
            "-DWEBV_SHARED_LIBRARY_SUFFIX=${CMAKE_SHARED_LIBRARY_SUFFIX}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/build/install_smoke_test.cmake"
    )
    set_tests_properties(webv.install.smoke PROPERTIES RUN_SERIAL TRUE)

    # Checks of the build and packaging files (tests/build/*_test.cmake).
    function(webv_add_script_test name script)
        add_test(NAME webv.build.${name}
            COMMAND "${CMAKE_COMMAND}"
                "-DWEBV_SOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
                "-DWEBV_WORK_DIR=${CMAKE_BINARY_DIR}/test-work/${name}"
                ${ARGN}
                -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/build/${script}"
        )
    endfunction()

    webv_add_script_test(pinned_versions pinned_versions_test.cmake)

    webv_add_script_test(cli_options cli_options_test.cmake
        "-DWEBV_EXECUTABLE=$<TARGET_FILE:webv>"
    )

    webv_add_script_test(cli_rejection cli_rejection_test.cmake
        "-DWEBV_EXECUTABLE=$<TARGET_FILE:webv>"
    )

    webv_add_script_test(install_smoke_failures install_smoke_failure_test.cmake
        "-DWEBV_BUILD_DIR=${CMAKE_BINARY_DIR}"
        "-DWEBV_CONFIG=$<CONFIG>"
        "-DWEBV_SMOKE_SCRIPT=${CMAKE_CURRENT_SOURCE_DIR}/tests/build/install_smoke_test.cmake"
        "-DWEBV_EXECUTABLE_SUFFIX=${CMAKE_EXECUTABLE_SUFFIX}"
        "-DWEBV_SHARED_LIBRARY_PREFIX=${CMAKE_SHARED_LIBRARY_PREFIX}"
        "-DWEBV_SHARED_LIBRARY_SUFFIX=${CMAKE_SHARED_LIBRARY_SUFFIX}"
    )

    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        webv_add_script_test(exported_symbols exported_symbols_test.cmake
            "-DWEBV_NM=${CMAKE_NM}"
            "-DWEBV_CORE_LIBRARY=$<TARGET_FILE:webv_core>"
        )

        find_program(WEBV_PKG_CONFIG_PROGRAM pkg-config)
        webv_add_script_test(configure_options configure_options_test.cmake
            "-DWEBV_MAKE_PROGRAM=${CMAKE_MAKE_PROGRAM}"
            "-DWEBV_CXX_COMPILER=${CMAKE_CXX_COMPILER}"
            "-DWEBV_PREFIX_PATH=${CMAKE_PREFIX_PATH}"
            "-DWEBV_TOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE}"
            "-DWEBV_PKG_CONFIG=${WEBV_PKG_CONFIG_PROGRAM}"
        )

        webv_add_script_test(prepare_vcpkg prepare_vcpkg_test.cmake)
    endif()

    # Checks of the Docker target, from any host that has the Docker CLI.
    find_program(WEBV_DOCKER_PROGRAM docker)
    if(WEBV_DOCKER_PROGRAM)
        webv_add_script_test(compose_config compose_config_test.cmake
            "-DWEBV_DOCKER=${WEBV_DOCKER_PROGRAM}"
        )
        foreach(check container_image container_health)
            webv_add_script_test(${check} ${check}_test.cmake
                "-DWEBV_DOCKER=${WEBV_DOCKER_PROGRAM}"
                "-DWEBV_IMAGE=webv-backend:local"
            )
            set_tests_properties(webv.build.${check} PROPERTIES
                SKIP_REGULAR_EXPRESSION "SKIP: "
            )
        endforeach()
    endif()
endif()
