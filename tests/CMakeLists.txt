include(FetchContent)
# Without this policy, CMake 4 rejects doctest's old cmake_minimum_required.
set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
FetchContent_Declare(doctest
    URL https://github.com/doctest/doctest/archive/refs/tags/v2.5.3.tar.gz
    URL_HASH SHA256=174ebc4e769928959614789c5b4e9c3d0a0f81a62bb608756b127bfebfb21331
    SYSTEM)
set(DOCTEST_NO_INSTALL ON)
FetchContent_MakeAvailable(doctest)

add_executable(sqltools_strict_tests
    TestMain.cpp
    GridRowIdEditTests.cpp)
target_link_libraries(sqltools_strict_tests PRIVATE sqltools_strict doctest::doctest)
# doctest 2.5.3 under MSVC 14.5x: errors C2027 on std::basic_ostream without the standard headers.
target_compile_definitions(sqltools_strict_tests PRIVATE
    $<$<CXX_COMPILER_ID:MSVC>:DOCTEST_CONFIG_USE_STD_HEADERS>)
add_test(NAME sqltools_strict_tests COMMAND sqltools_strict_tests)
