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
    GridRowIdEditTests.cpp
    JsonWriterTests.cpp
    SqlArenaTests.cpp
    SqlNumberTests.cpp
    SqlFormatTests.cpp
    SqlValueTests.cpp
    ToCharCorpusTests.cpp
    ValueDictTests.cpp
    ValueTableInternTests.cpp
    ValueTableSortTests.cpp
    ValueTableTests.cpp)
# sqltools_core too: a file is put under test before it enters the strict list (quality/strict-files.txt).
target_link_libraries(sqltools_strict_tests PRIVATE sqltools_strict sqltools_core doctest::doctest)
# doctest 2.5.3 under MSVC 14.5x: errors C2027 on std::basic_ostream without the standard headers.
target_compile_definitions(sqltools_strict_tests PRIVATE
    $<$<CXX_COMPILER_ID:MSVC>:DOCTEST_CONFIG_USE_STD_HEADERS>)
# The TO_CHAR corpus is read where it is committed, so that a regenerated corpus needs no rebuild.
target_compile_definitions(sqltools_strict_tests PRIVATE
    SQLTOOLS_TOCHAR_CORPUS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/oracle")
add_test(NAME sqltools_strict_tests COMMAND sqltools_strict_tests)
