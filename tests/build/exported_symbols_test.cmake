# webv_core must export its public API and nothing else (hidden visibility).
# Add new public functions to the expected list deliberately.
set(expected
    "webv::api::HttpServer::HttpServer(webv::api::CliOptions)"
    "webv::api::HttpServer::start()"
    "webv::api::HttpServer::stop()"
    "webv::api::HttpServer::wait()"
    "webv::api::HttpServer::~HttpServer()"
    "webv::api::SessionStore::SessionStore(webv::api::SessionTokens, std::chrono::time_point<std::chrono::_V2::steady_clock, std::chrono::duration<long, std::ratio<1l, 1000000000l> > >)"
    "webv::api::SessionStore::isAuthenticated(std::basic_string_view<char, std::char_traits<char> >) const"
    "webv::api::SessionStore::redeem(std::basic_string_view<char, std::char_traits<char> >, std::chrono::time_point<std::chrono::_V2::steady_clock, std::chrono::duration<long, std::ratio<1l, 1000000000l> > >)"
    "webv::api::SessionStore::revoke()"
    "webv::api::parseCliOptions(std::span<std::basic_string_view<char, std::char_traits<char> > const, 18446744073709551615ul>)"
    "webv::core::version()"
    "webv::infrastructure::openBrowser(std::__cxx11::basic_string<char, std::char_traits<char>, std::allocator<char> > const&)"
    "webv::infrastructure::StaticResources::StaticResources(std::filesystem::__cxx11::path)"
    "webv::infrastructure::StaticResources::read[abi:cxx11](std::basic_string_view<char, std::char_traits<char> >) const"
)
list(SORT expected)

execute_process(
    COMMAND "${WEBV_NM}" -D --defined-only -C "${WEBV_CORE_LIBRARY}"
    RESULT_VARIABLE result
    OUTPUT_VARIABLE output
    ERROR_VARIABLE error
)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "nm failed: ${error}")
endif()

string(REGEX MATCHALL "[^\n]+" lines "${output}")
set(actual)
foreach(line IN LISTS lines)
    string(REGEX REPLACE "^[0-9a-f]* *[A-Za-z] " "" symbol "${line}")
    list(APPEND actual "${symbol}")
endforeach()
list(SORT actual)
# nm lists each constructor and destructor variant under one name.
list(REMOVE_DUPLICATES actual)

if(NOT actual STREQUAL expected)
    message(FATAL_ERROR
        "Unexpected exports.\n  expected: ${expected}\n  actual:   ${actual}")
endif()
