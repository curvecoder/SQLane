// DdlText: the scanning of the source text the DDL writers copy from the database (blanks, comments,
// identifiers, owner-qualified names) and the writing of that text as a block of lines.
#include "MetaDictionary/DdlText.h"
#include "MetaDictionary/TextOutput.h"
#include "ShippedLanguages.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <string>
#include <string_view>

using OraMetaDict::TextOutputInMEM;

namespace {

std::size_t BackSpace(std::string_view text)
{
    return OraMetaDict::skip_back_space(text);
}

std::string WordSP(const char* text)
{
    return std::string(OraMetaDict::get_word_SP(text));
}

std::size_t SpaceAndComments(std::string_view text)
{
    return OraMetaDict::skip_space_and_comments(text);
}

std::string WordID(const char* text)
{
    return std::string(OraMetaDict::get_word_ID(text));
}

std::size_t DbName(const char* text)
{
    return OraMetaDict::skip_db_name(text);
}

int Lines(const char* text)
{
    return OraMetaDict::count_lines(text);
}

void TextBlock(TextOutputInMEM& out, std::string_view text, bool trunc, bool strip)
{
    OraMetaDict::write_text_block(out, text, trunc, strip);
}

class BlockOutput {
public:
    std::string Block(std::string_view text, bool trunc, bool strip)
    {
        m_out.Erase();
        TextBlock(m_out, text, trunc, strip);
        return Text();
    }

    std::string OpenBlock(std::string_view text, bool trunc, bool strip)
    {
        m_out.Erase();
        OraMetaDict::write_open_text_block(m_out, text, trunc, strip);
        return Text();
    }

    std::string Clause(const std::string& text)
    {
        m_out.Erase();
        OraMetaDict::write_substituted_clause(m_out, text);
        return Text();
    }

    // SetIndent takes a positive width only: an unindented clause goes through Clause.
    std::string IndentedClause(const std::string& text, int indent)
    {
        m_out.SetIndent(indent);
        return Clause(text);
    }

private:
    [[nodiscard]] std::string Text() const
    {
        return {m_out.GetData(), static_cast<std::size_t>(m_out.GetLength())};
    }

    ShippedLanguages m_languages;
    TextOutputInMEM m_out{false};
};

} // namespace

TEST_CASE("skip_back_space_WhenTextEndsWithBlanks_ReturnsLengthWithoutThem")
{
    CHECK(BackSpace("abc  \t\n") == 3);
    CHECK(BackSpace("a b ") == 3);
    CHECK(BackSpace("abc\r\n") == 3);
}

TEST_CASE("skip_back_space_WhenTextIsEmptyOrBlank_ReturnsZero")
{
    CHECK(BackSpace("") == 0);
    CHECK(BackSpace("   ") == 0);
}

TEST_CASE("skip_back_space_WhenLengthIsShorterThanText_IgnoresTheRest")
{
    CHECK(BackSpace(std::string_view("a b ").substr(0, 2)) == 1);
}

TEST_CASE("get_word_SP_WhenWordFollowsBlanksAndPunctuation_ReturnsTheWord")
{
    CHECK(WordSP("  (abc def") == "abc");
    CHECK(WordSP("PACKAGE BODY x") == "PACKAGE");
    CHECK(WordSP("body\nis") == "body");
}

TEST_CASE("get_word_SP_WhenTextHasNoWord_ReturnsEmptyWord")
{
    CHECK(WordSP("").empty());
    CHECK(WordSP("  ;(  ").empty());
}

TEST_CASE("skip_space_and_comments_WhenTextStartsWithBlanksAndComments_ReturnsOffsetOfFirstToken")
{
    CHECK(SpaceAndComments("  -- note\n  /* c */ x") == 20);
    CHECK(SpaceAndComments("/**/x") == 4);
    CHECK(SpaceAndComments("x  ") == 0);
}

TEST_CASE("skip_space_and_comments_WhenTextIsBlank_ReturnsItsLength")
{
    CHECK(SpaceAndComments("") == 0);
    CHECK(SpaceAndComments(" \t\n") == 3);
}

TEST_CASE("skip_space_and_comments_WhenLineCommentIsNotTerminated_StopsAtEndOfText")
{
    // The bytes after the end of the text are known: the scan must not reach them.
    const std::string_view text = std::string_view("-- x\0abc", 8).substr(0, 4);

    CHECK(SpaceAndComments(text) == 4);
}

TEST_CASE("skip_space_and_comments_WhenBlockCommentIsNotClosed_StopsAtEndOfText")
{
    const std::string_view text = std::string_view("/* x\0\0ab", 8).substr(0, 4);

    CHECK(SpaceAndComments(text) == 4);
}

TEST_CASE("get_word_ID_WhenIdentifierIsPlain_ReturnsItAfterBlanksAndComments")
{
    CHECK(WordID("  scott.emp") == "scott");
    CHECK(WordID("/*c*/ a$b#_1 rest") == "a$b#_1");
}

TEST_CASE("get_word_ID_WhenIdentifierIsQuoted_ReturnsItWithItsQuotes")
{
    CHECK(WordID("\"My Tab\" x") == "\"My Tab\"");
    CHECK(WordID("\"abc") == "\"abc");
}

TEST_CASE("get_word_ID_WhenTextStartsWithPunctuation_ReturnsEmptyWord")
{
    CHECK(WordID("(x").empty());
    CHECK(WordID("").empty());
}

TEST_CASE("skip_db_name_WhenNameIsOwnerQualified_ReturnsOffsetAfterTheName")
{
    CHECK(DbName("owner . name rest") == 12);
    CHECK(DbName("\"Sc\".\"Ob\" x") == 9);
    CHECK(DbName("/*c*/ owner/*d*/./*e*/name rest") == 26);
}

TEST_CASE("skip_db_name_WhenNameIsNotQualified_ReturnsOffsetAfterTheName")
{
    CHECK(DbName("name rest") == 4);
    CHECK(DbName("  name") == 6);
}

TEST_CASE("count_lines_WhenTextHasLineFeeds_ReturnsTheirNumber")
{
    CHECK(Lines("a\nb\nc") == 2);
    CHECK(Lines("abc\n") == 1);
    CHECK(Lines("") == 0);
}

TEST_CASE("write_text_block_WhenNotTruncated_WritesTextWithoutTrailingBlanksAsOneLine")
{
    BlockOutput output;

    CHECK(output.Block("a  \n\n  b\n\n\n", false, false) == "a  \n\n  b\n");
}

TEST_CASE("write_text_block_WhenTruncated_WritesEachLineWithoutTrailingBlanksNorTrailingEmptyLines")
{
    BlockOutput output;

    CHECK(output.Block("a  \n\n  b\n\n\n", true, false) == "a\n\n  b\n");
}

TEST_CASE("write_text_block_WhenTruncatedAndStripped_SkipsEmptyLines")
{
    BlockOutput output;

    CHECK(output.Block("a  \n\n  b\n\n\n", true, true) == "a\n  b\n");
    CHECK(output.Block("x\r\n\r\ny\r\n", true, true) == "x\ny\n");
}

TEST_CASE("write_text_block_WhenLengthIsShorterThanText_WritesOnlyThatPart")
{
    BlockOutput output;
    const std::string_view text("a\nb\nc");

    CHECK(output.Block(text.substr(0, 3), true, false) == "a\nb\n");
    CHECK(output.Block(text.substr(0, 3), false, false) == "a\nb\n");
}

TEST_CASE("write_open_text_block_WhenNotTruncated_LeavesTheTextWithoutTrailingBlanksOpen")
{
    BlockOutput output;

    CHECK(output.OpenBlock("a  \n\n  b\n\n\n", false, false) == "a  \n\n  b");
}

TEST_CASE("write_open_text_block_WhenTruncated_EndsEveryLineButTheLast")
{
    BlockOutput output;

    CHECK(output.OpenBlock("a  \n\n  b  \n\n\n", true, false) == "a\n\n  b");
    CHECK(output.OpenBlock("a  \n\n  b  \n\n\n", true, true) == "a\n  b");
}

TEST_CASE("write_substituted_clause_WhenNameHasSymbols_WritesLowerCaseSubstitutionVariable")
{
    BlockOutput output;

    CHECK(output.Clause("Emp-Tab") == "&emp_tab_st\n");
    CHECK(output.IndentedClause("EMP$1", 2) == "  &emp_1_st\n");
}

TEST_CASE("write_substituted_clause_WhenNameIsLong_TruncatesToThirtyCharactersWithSuffix")
{
    BlockOutput output;
    const std::string name(40, 'A');

    CHECK(output.Clause(name) == "&" + std::string(27, 'a') + "_st\n");
}

TEST_CASE("equals_ignoring_case_WhenTextsDifferOnlyByTheCaseOfTheirLetters_ReturnsTrue")
{
    CHECK(OraMetaDict::equals_ignoring_case("Package Body", "PACKAGE BODY"));
}

TEST_CASE("equals_ignoring_case_WhenOneTextStartsTheOther_ReturnsFalse")
{
    CHECK_FALSE(OraMetaDict::equals_ignoring_case("PACKAGE", "PACKAGE BODY"));
    CHECK_FALSE(OraMetaDict::equals_ignoring_case("PACKAGE BODY", "package"));
}
