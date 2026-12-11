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
    ActivityLogTests.cpp
    AlternativeQuoteTests.cpp
    Base64TextTests.cpp
    ByteSizeFormatterTests.cpp
    PasswordPromptTests.cpp
    CheckRunnerTests.cpp
    CommandParserTests.cpp
    ConnectionElementsTests.cpp
    ConnectionFoldersTests.cpp
    BlockModeTests.cpp
    CodeFragmentAlignerTests.cpp
    DelimitersMapTests.cpp
    EditContextBaseTests.cpp
    ExplainPlanMarkdownTests.cpp
    HealthReportWriterTests.cpp
    QuickChecksTests.cpp
    ReclaimableSpaceTests.cpp
    ReportLocationTests.cpp
    SpaceUsageTests.cpp
    GridRowIdEditTests.cpp
    IconStyleTests.cpp
    RoundedOutlineTests.cpp
    IndentTypeTests.cpp
    JsonWriterTests.cpp
    LineIdTests.cpp
    LineSorterTests.cpp
    LineSplitterTests.cpp
    LineStatusMapTests.cpp
    LineTokenizerTests.cpp
    LineTransformsTests.cpp
    HubCatalogEditsTests.cpp
    HubCatalogTests.cpp
    HubProbeTests.cpp
    ScrollThumbGeometryTests.cpp
    LauncherImportTests.cpp
    LaunchEnvironmentTests.cpp
    ClientSelectionTests.cpp
    ProfileReferenceTests.cpp
    MarkdownTableWriterTests.cpp
    MultilineQuotesScannerTests.cpp
    MyUtfTests.cpp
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
    SessionScriptsTests.cpp
    SchemaDiagramTests.cpp
    SqlNameQuoterTests.cpp
    SecretCipherTests.cpp
    SecretKeyringTests.cpp
    SearcherTests.cpp
    SequenceIdTests.cpp
    SqlArenaTests.cpp
    SqlNumberTests.cpp
    InvalidObjectsTests.cpp
    CompilationErrorsTests.cpp
    ReportScopeTests.cpp
    ReportScopePreviewTests.cpp
    ReportScopeToolsTests.cpp
    TablespaceScriptTests.cpp
    CancelRequestTests.cpp
    PasswordClauseMaskerTests.cpp
    UserScriptTests.cpp
    MarkdownPageTests.cpp
    PreviewTabPlacementTests.cpp
    UnindexedForeignKeysTests.cpp
    SqlFormatTests.cpp
    SqlPlusLaunchTests.cpp
    SquareTests.cpp
    SqlValueTests.cpp
    TimeZoneOffsetParserTests.cpp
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
# doctest 2.5.3 with the MSVC 14.5x standard library, under cl as under clang-cl: std::basic_ostream is
# incomplete without the standard headers.
target_compile_definitions(sqltools_strict_tests PRIVATE
    $<$<BOOL:${MSVC}>:DOCTEST_CONFIG_USE_STD_HEADERS>)
# The TO_CHAR corpus is read where it is committed, so that a regenerated corpus needs no rebuild.
target_compile_definitions(sqltools_strict_tests PRIVATE
    SQLTOOLS_TOCHAR_CORPUS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/oracle")
add_test(NAME sqltools_strict_tests COMMAND sqltools_strict_tests)

# The editor assembled from its legacy sources (sqltools_editor, built for GCC and Clang only): compiled
# without the strict options, which belong to the strict files and not to the legacy headers it includes.
if(TARGET sqltools_editor)
    add_executable(sqltools_editor_tests
        TestMain.cpp
        EditContextBlocksTests.cpp
        EditContextBulkTests.cpp
        EditContextColumnsTests.cpp
        EditContextColumnarTests.cpp
        EditContextIndentTests.cpp
        EditContextNavigationTests.cpp
        EditContextScanTests.cpp
        EditContextSearchTests.cpp
        EditContextSelectionTests.cpp
        EditContextSmokeTests.cpp
        EditContextTypingTests.cpp
        DdlTextTests.cpp
        LoaderTableTests.cpp
        LoaderTests.cpp
        MetaClusterTests.cpp
        MetaColumnTests.cpp
        MetaConstraintTests.cpp
        MetaDictionaryTests.cpp
        MetaGrantTests.cpp
        MetaIndexTests.cpp
        MetaPlsCodeTests.cpp
        MetaSequenceTests.cpp
        MetaSettingsTests.cpp
        MetaSnapshotLogTests.cpp
        MetaStorageTests.cpp
        MetaSynonymTests.cpp
        MetaTableTests.cpp
        MetaTriggerTests.cpp
        MetaViewTests.cpp
        OESettingsTests.cpp
        OEStorageTests.cpp
        OEUndoTests.cpp
        ShippedLanguages.cpp
        TextOutputTests.cpp)
    target_link_libraries(sqltools_editor_tests PRIVATE sqltools_editor doctest::doctest)
    # The legacy headers are not self-contained: like the sources, they expect the precompiled header first.
    target_compile_options(sqltools_editor_tests PRIVATE -include "${PROJECT_SOURCE_DIR}/compat/winapi/stdafx.h")
    # The language definitions the application ships, copied: LanguageXmlStreamer rewrites a file it upgrades.
    configure_file("${PROJECT_SOURCE_DIR}/SQLTools/Settings/Data/languages.xml"
        "${CMAKE_CURRENT_BINARY_DIR}/languages.xml" COPYONLY)
    target_compile_definitions(sqltools_editor_tests PRIVATE
        SQLTOOLS_LANGUAGES_XML=L"${CMAKE_CURRENT_BINARY_DIR}/languages.xml")
    add_test(NAME sqltools_editor_tests COMMAND sqltools_editor_tests)
endif()
