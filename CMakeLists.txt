cmake_minimum_required(VERSION 3.25)
# The application itself is built by SQLTools/SQLTools.vcxproj (MFC, MSBuild). This project builds and
# tests the part of the code base that does not depend on MFC, so that it can be checked by the harness
# (verify.ps1) on Windows and on Linux.
project(SQLToolsCore LANGUAGES CXX)

option(WARNINGS_AS_ERRORS "Treat warnings as errors in the strict files" OFF)
option(SQLTOOLS_SANITIZERS "Enable ASan and UBSan (GCC/Clang)" OFF)
option(SQLTOOLS_COVERAGE "Instrument coverage (GCC)" OFF)
option(BUILD_TESTING "Build the tests" ON)

set(CMAKE_CXX_EXTENSIONS OFF)

# Options carried by an interface library rather than add_compile_options: the legacy files and the
# third-party dependencies (doctest) must not inherit /WX or -Werror.
add_library(sqltools_strict_options INTERFACE)
target_compile_features(sqltools_strict_options INTERFACE cxx_std_17)
if(MSVC)
    target_compile_options(sqltools_strict_options INTERFACE
        /W4 /permissive- /utf-8 /external:anglebrackets /external:W0
        $<$<BOOL:${WARNINGS_AS_ERRORS}>:/WX>)
else()
    target_compile_options(sqltools_strict_options INTERFACE
        -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow
        $<$<BOOL:${WARNINGS_AS_ERRORS}>:-Werror>)
endif()
if(SQLTOOLS_SANITIZERS AND NOT MSVC)
    target_compile_options(sqltools_strict_options INTERFACE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(sqltools_strict_options INTERFACE -fsanitize=address,undefined)
endif()
if(SQLTOOLS_COVERAGE AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    target_compile_options(sqltools_strict_options INTERFACE --coverage)
    target_link_options(sqltools_strict_options INTERFACE --coverage)
endif()

# Boost.Regex, vendored with the application (SQLTools/ThirdParty): the editor's search goes through its
# wide POSIX interface. Built apart from the strict files, so that it inherits none of their options.
set(boost_root "${CMAKE_CURRENT_SOURCE_DIR}/SQLTools/ThirdParty/boost_1_88_0")
add_library(boost_regex_posix STATIC "${boost_root}/libs/regex/src/wide_posix_api.cpp")
target_include_directories(boost_regex_posix SYSTEM PUBLIC "${boost_root}")
target_compile_definitions(boost_regex_posix PUBLIC BOOST_REGEX_NO_LIB BOOST_REGEX_STATIC_LINK)
target_compile_features(boost_regex_posix PUBLIC cxx_std_17)

# The strict library is built from quality/strict-files.txt, the list verify.ps1 judges: a file added
# there is compiled with warnings as errors and measured for coverage without touching this script.
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/quality/strict-files.txt" strict_sources REGEX "^[^#].*\\.cpp$")
list(TRANSFORM strict_sources PREPEND "${CMAKE_CURRENT_SOURCE_DIR}/")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/quality/strict-files.txt")

add_library(sqltools_strict STATIC ${strict_sources})
target_include_directories(sqltools_strict PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/SQLTools" "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(sqltools_strict PUBLIC sqltools_strict_options boost_regex_posix)

# The editor's legacy sources (EditContext, Storage, UndoStack, Settings, LanguageSupportFactory and its language
# supports) and the dictionary loaders of MetaDictionary, compiled outside the strict rules so that they can be
# tested on Linux. They go strict one at a time, like the rest of the list; until then no -Werror and no strict
# warnings apply to them. Their Win32 and MFC calls are answered by compat/winapi, written for GCC and Clang:
# MSVC has the real ones, and MSBuild builds the application with them, so this library is not built by MSVC.
if(NOT MSVC)
    find_package(Threads REQUIRED)
    # TinyXML, vendored with the application: the editor reads its language definitions with it.
    set(tinyxml_root "${CMAKE_CURRENT_SOURCE_DIR}/SQLTools/ThirdParty/tinyxml")
    add_library(tinyxml STATIC
        "${tinyxml_root}/tinyxml.cpp" "${tinyxml_root}/tinyxmlerror.cpp" "${tinyxml_root}/tinyxmlparser.cpp")
    target_include_directories(tinyxml SYSTEM PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/SQLTools/ThirdParty")
    target_compile_definitions(tinyxml PUBLIC TIXML_USE_STL)
    target_compile_features(tinyxml PUBLIC cxx_std_17)

    # The strict files of the editor (quality/strict-editor-files.txt): held to the rules of the strict list,
    # but they compile only with the legacy editor below, hence outside MSVC as well. An object library, built
    # into sqltools_editor: the legacy sources and these call each other.
    file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/quality/strict-editor-files.txt" strict_editor_sources REGEX "^[^#].*\\.cpp$")
    list(TRANSFORM strict_editor_sources PREPEND "${CMAKE_CURRENT_SOURCE_DIR}/")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/quality/strict-editor-files.txt")
    add_library(sqltools_strict_editor OBJECT ${strict_editor_sources})
    target_include_directories(sqltools_strict_editor BEFORE PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/compat/winapi")
    target_include_directories(sqltools_strict_editor PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/SQLTools" "${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_libraries(sqltools_strict_editor PRIVATE sqltools_strict_options boost_regex_posix tinyxml)

    add_library(sqltools_editor STATIC
        $<TARGET_OBJECTS:sqltools_strict_editor>
        compat/winapi/afxmt.cpp
        compat/winapi/ExceptionHandlingStandIn.cpp
        compat/winapi/ResourceTextStandIn.cpp
        compat/winapi/Win32Api.cpp
        SQLTools/Text/MyUtf.cpp
        SQLTools/Text/StringTransforms.cpp
        SQLTools/Text/Substitutor.cpp
        SQLTools/Platform/XmlDocumentFile.cpp
        SQLTools/Controls/VisualAttributes.cpp
        SQLTools/OpenEditor/OEPairMatchLanguageSupport.cpp
        SQLTools/OpenEditor/OEHighlighter.cpp
        SQLTools/OpenEditor/OEHighlighter_1.cpp
        SQLTools/OpenEditor/OEHighlighter_2.cpp
        SQLTools/OpenEditor/OELanguage.cpp
        SQLTools/OpenEditor/OELanguageSupportFactory.cpp
        SQLTools/OpenEditor/OELanguageXmlStreamer.cpp
        SQLTools/OpenEditor/OEParseQueue.cpp
        SQLTools/OpenEditor/OEPlsSqlParser.cpp
        SQLTools/OpenEditor/OEPlsSqlSupport.cpp
        SQLTools/OpenEditor/OEPlsSqlSyntax.cpp
        SQLTools/OpenEditor/OEPlsSqlSyntaxImpl.cpp
        SQLTools/OpenEditor/OEPlsSqlSyntaxImpl2.cpp
        SQLTools/OpenEditor/OESmartIndent.cpp
        SQLTools/OpenEditor/OETemplates.cpp
        SQLTools/MetaDictionary/Loader.cpp
        SQLTools/MetaDictionary/Loader_Cluster.cpp
        SQLTools/MetaDictionary/Loader_Constraint.cpp
        SQLTools/MetaDictionary/Loader_DBLink.cpp
        SQLTools/MetaDictionary/Loader_Grant.cpp
        SQLTools/MetaDictionary/Loader_Index.cpp
        SQLTools/MetaDictionary/Loader_PLSCode.cpp
        SQLTools/MetaDictionary/Loader_Sequence.cpp
        SQLTools/MetaDictionary/Loader_SnapshotLog.cpp
        SQLTools/MetaDictionary/Loader_Synonym.cpp
        SQLTools/MetaDictionary/Loader_Table.cpp
        SQLTools/MetaDictionary/Loader_Trigger.cpp
        SQLTools/MetaDictionary/Loader_View.cpp)
    target_compile_features(sqltools_editor PUBLIC cxx_std_17)
    # compat/winapi first: its stdafx.h replaces the MFC one for "#include "stdafx.h"".
    target_include_directories(sqltools_editor BEFORE PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/compat/winapi")
    target_include_directories(sqltools_editor PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/SQLTools" "${CMAKE_CURRENT_SOURCE_DIR}")
    # LINK_ONLY: the warning options of the strict library are not usage requirements of these files.
    target_link_libraries(sqltools_editor PUBLIC $<LINK_ONLY:sqltools_strict> boost_regex_posix tinyxml Threads::Threads)
    target_link_options(sqltools_editor INTERFACE $<TARGET_PROPERTY:sqltools_strict_options,INTERFACE_LINK_OPTIONS>)
endif()

if(BUILD_TESTING)
    enable_testing()
    add_subdirectory(tests)
endif()
