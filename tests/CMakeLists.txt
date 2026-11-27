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
    AlternativeQuoteTests.cpp
    Base64TextTests.cpp
    CommandParserTests.cpp
    BlockModeTests.cpp
    CodeFragmentAlignerTests.cpp
    DelimitersMapTests.cpp
    EditContextBaseTests.cpp
    GridRowIdEditTests.cpp
    IndentTypeTests.cpp
    JsonWriterTests.cpp
    LineIdTests.cpp
    LineSorterTests.cpp
    LineSplitterTests.cpp
    LineStatusMapTests.cpp
    LineTokenizerTests.cpp
    LineTransformsTests.cpp
    LaunchPlanTests.cpp
    MultilineQuotesScannerTests.cpp
    OEStringTests.cpp
    OutlineProductsTests.cpp
    PlSqlAnalyserTests.cpp
    PlSqlIdentifierTests.cpp
    PlSqlParserExTests.cpp
    PlsSqlParserTests.cpp
    PositionTests.cpp
    QuickArrayTests.cpp
    ProtectedValueTests.cpp
    QuickQueryStatusTests.cpp
    RandomBookmarkTests.cpp
    ScriptAnalyserTests.cpp
    SecretCipherTests.cpp
    SecretKeyringTests.cpp
    SearcherTests.cpp
    SequenceIdTests.cpp
    SqlArenaTests.cpp
    SqlNumberTests.cpp
    SqlFormatTests.cpp
    SqlPlusLaunchTests.cpp
    SquareTests.cpp
    SqlValueTests.cpp
    ToCharCorpusTests.cpp
    ValueDictTests.cpp
    ValueTableInternTests.cpp
    ValueTableSortTests.cpp
    StorageStringTests.cpp
    StringTableTests.cpp
    TabColumnsTests.cpp
    ValueTableTests.cpp
    WordBoundsTests.cpp
    XlsxCellMapTests.cpp)
target_link_libraries(sqltools_strict_tests PRIVATE sqltools_strict doctest::doctest)
# doctest 2.5.3 under MSVC 14.5x: errors C2027 on std::basic_ostream without the standard headers.
target_compile_definitions(sqltools_strict_tests PRIVATE
    $<$<CXX_COMPILER_ID:MSVC>:DOCTEST_CONFIG_USE_STD_HEADERS>)
# The TO_CHAR corpus is read where it is committed, so that a regenerated corpus needs no rebuild.
target_compile_definitions(sqltools_strict_tests PRIVATE
    SQLTOOLS_TOCHAR_CORPUS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/oracle")
add_test(NAME sqltools_strict_tests COMMAND sqltools_strict_tests)
