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

# The strict library is built from quality/strict-files.txt, the list verify.ps1 judges: a file added
# there is compiled with warnings as errors and measured for coverage without touching this script.
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/quality/strict-files.txt" strict_sources REGEX "^[^#].*\\.cpp$")
list(TRANSFORM strict_sources PREPEND "${CMAKE_CURRENT_SOURCE_DIR}/")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/quality/strict-files.txt")

add_library(sqltools_strict STATIC ${strict_sources})
target_include_directories(sqltools_strict PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/SQLTools")
target_link_libraries(sqltools_strict PUBLIC sqltools_strict_options)

# The other MFC-free files: compiled here so that a change breaking them on either compiler is seen,
# but not judged yet (no warnings as errors, no coverage threshold). Each one moves to the strict list
# once it passes the strict rules.
add_library(sqltools_core STATIC
    SQLTools/Common/JsonWriter.cpp
    SQLTools/Common/SqlFormat.cpp
    SQLTools/Common/SqlNumber.cpp
    SQLTools/Common/SqlValue.cpp
    SQLTools/Common/ValueDict.cpp
    SQLTools/OpenGrid/ValueTable.cpp
    SQLTools/OpenGrid/XlsxCellMap.cpp)
if(WIN32)
    # The arena reserves its address space with VirtualAlloc: Windows only.
    target_sources(sqltools_core PRIVATE SQLTools/Common/SqlArena.cpp)
endif()
target_compile_features(sqltools_core PUBLIC cxx_std_17)
target_include_directories(sqltools_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/SQLTools")
if(MSVC)
    target_compile_options(sqltools_core PRIVATE /utf-8)
endif()

if(BUILD_TESTING)
    enable_testing()
    add_subdirectory(tests)
endif()
