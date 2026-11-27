#include "OpenEditor/CodeFragmentAligner.h"
#include "OpenEditor/TabColumns.h"

#include <doctest/doctest.h>

using OpenEditor::CodeFragmentAligner;
using OpenEditor::TabColumns;

TEST_CASE("Indent_WhenCursorIsRightOfTheLineIndent_ReturnsTheLineIndent")
{
    CHECK(CodeFragmentAligner(L"    abc", 10, TabColumns(4)).Indent() == 4);
    CHECK(CodeFragmentAligner(L"\t abc", 10, TabColumns(4)).Indent() == 5);
    CHECK(CodeFragmentAligner(L"abc", 2, TabColumns(4)).Indent() == 0);
}

TEST_CASE("Indent_WhenCursorIsLeftOfTheLineIndent_ReturnsTheCursorColumn")
{
    CHECK(CodeFragmentAligner(L"    abc", 2, TabColumns(4)).Indent() == 2);
}

TEST_CASE("Indent_WhenLineIsEmpty_ReturnsTheCursorColumn")
{
    CHECK(CodeFragmentAligner(L"", 6, TabColumns(4)).Indent() == 6);
}

TEST_CASE("Indent_WhenLineHoldsOnlyBlanks_ReturnsTheirWidthAtMost")
{
    CHECK(CodeFragmentAligner(L"   ", 10, TabColumns(4)).Indent() == 3);
    CHECK(CodeFragmentAligner(L"\t", 10, TabColumns(8)).Indent() == 8);
    CHECK(CodeFragmentAligner(L"   ", 1, TabColumns(4)).Indent() == 1);
}

TEST_CASE("Align_WhenFragmentHasSeveralLines_IndentsTheLinesAfterTheFirst")
{
    const CodeFragmentAligner aligner(L"  x", 5, TabColumns(4));

    CHECK(aligner.Align(L"a\r\nb\rc\nd") == L"a\n  b\n  c\n  d");
}

TEST_CASE("Align_WhenFragmentHasEmptyLines_LeavesThemEmpty")
{
    const CodeFragmentAligner aligner(L"  x", 5, TabColumns(4));

    CHECK(aligner.Align(L"a\n\n\nb") == L"a\n\n\n  b");
    CHECK(aligner.Align(L"\nb") == L"\n  b");
}

TEST_CASE("Align_WhenFragmentEndsWithALineBreak_DropsIt")
{
    const CodeFragmentAligner aligner(L"  x", 5, TabColumns(4));

    CHECK(aligner.Align(L"a\nb\n") == L"a\n  b");
    CHECK(aligner.Align(L"a\n\n") == L"a\n");
}

TEST_CASE("Align_WhenFragmentHasOneLineOrNone_ReturnsItAsIs")
{
    const CodeFragmentAligner aligner(L"  x", 5, TabColumns(4));

    CHECK(aligner.Align(L"abc") == L"abc");
    CHECK(aligner.Align(L"").empty());
}
