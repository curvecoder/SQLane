// TextOutput: the text stream the DDL of the schema objects is written to, in memory (TextOutputInMEM) or in
// a C file (TextOutputInFILE), with the indentation, the quoting of the database names and the line counter.
#include "MetaDictionary/TextOutput.h"
#include "OpenEditor/OELanguage.h"
#include "OpenEditor/OELanguageXmlStreamer.h"

#include <doctest/doctest.h>

#include <cstdio>
#include <list>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

using OraMetaDict::TextOutputInFILE;
using OraMetaDict::TextOutputInMEM;

namespace {

// TextOutput takes the SQL keywords from the PL/SQL language of the editor: the languages the application
// ships.
void LoadLanguages()
{
    OpenEditor::LanguagesCollection languages;
    OpenEditor::LanguageXmlStreamer(SQLTOOLS_LANGUAGES_XML) >> languages;
}

std::string TextOf(const TextOutputInMEM& out)
{
    return out.GetLength() == 0 ? std::string()
                                : std::string(out.GetData(), static_cast<size_t>(out.GetLength()));
}

class MemoryOutput {
public:
    explicit MemoryOutput(bool lowerNames = false)
    {
        LoadLanguages();
        m_out = std::make_unique<TextOutputInMEM>(lowerNames, 4);
    }

    TextOutputInMEM& Out() { return *m_out; }

    [[nodiscard]] std::string Text() const { return TextOf(*m_out); }

    std::string SafeName(const char* name)
    {
        m_out->Erase();
        m_out->SafeWriteDBName(name);
        return Text();
    }

private:
    std::unique_ptr<TextOutputInMEM> m_out;
};

using FilePtr = std::unique_ptr<std::FILE, int (*)(std::FILE*)>;

class FileOutput {
public:
    FileOutput() : m_file(std::tmpfile(), &std::fclose)
    {
        LoadLanguages();
        REQUIRE(m_file != nullptr);
        m_out = std::make_unique<TextOutputInFILE>(m_file.get(), false);
    }

    TextOutputInFILE& Out() { return *m_out; }

    std::string Text()
    {
        REQUIRE(std::fseek(m_file.get(), 0, SEEK_SET) == 0);
        std::string text;
        for (int ch = std::fgetc(m_file.get()); ch != EOF; ch = std::fgetc(m_file.get())) {
            text += static_cast<char>(ch);
        }
        return text;
    }

private:
    FilePtr m_file;
    std::unique_ptr<TextOutputInFILE> m_out;
};

} // namespace

TEST_CASE("Put_WhenTextIsAppendedInSeveralForms_KeepsTheTextInOrder")
{
    MemoryOutput memory;

    memory.Out().Put("abc");
    memory.Out().Put(std::string("de"));
    memory.Out().Put("fgh", 2);

    CHECK(memory.Text() == "abcdefg");
    CHECK(memory.Out().GetLength() == 7);
    CHECK(memory.Out().GetPosition() == 7);
    CHECK(std::string(memory.Out().GetData()) == "abcdefg");
}

TEST_CASE("Put_WhenTheTextExceedsTheInitialSize_GrowsTheBuffer")
{
    MemoryOutput memory;
    const std::string longText(100, 'x');

    memory.Out().Put(longText);
    memory.Out().Put(longText.c_str());

    CHECK(memory.Text() == longText + longText);
}

TEST_CASE("PutLine_WhenIndented_PrefixesTheIndentAndEndsTheLine")
{
    MemoryOutput memory;

    const int previous = memory.Out().SetIndent(4);
    memory.Out().PutLine("a");
    memory.Out().PutLine(std::string("b"));
    memory.Out().PutLine("cde", 2);

    CHECK(previous == 0);
    CHECK(memory.Text() == "    a\n    b\n    cd\n");
}

TEST_CASE("MoveIndent_WhenMovedForwardThenBack_ReturnsThePreviousIndent")
{
    MemoryOutput memory;

    const int first = memory.Out().MoveIndent(2);
    const int second = memory.Out().MoveIndent(3);
    const int third = memory.Out().MoveIndent(-5);
    memory.Out().PutIndent();
    memory.Out().Put("x");

    CHECK(first == 0);
    CHECK(second == 2);
    CHECK(third == 5);
    CHECK(memory.Text() == "x");
}

TEST_CASE("SafeWriteDBName_WhenTheNameIsRegular_WritesItUnquoted")
{
    MemoryOutput memory;

    CHECK(memory.SafeName("EMP_1$#") == "EMP_1$#");
    CHECK(memory.SafeName("X") == "X");
}

TEST_CASE("SafeWriteDBName_WhenLowerNamesIsSet_WritesTheRegularNameInLowerCase")
{
    MemoryOutput memory(true);

    CHECK(memory.SafeName("EMP_1$#") == "emp_1$#");
    CHECK(memory.SafeName("Emp") == "\"Emp\"");
}

TEST_CASE("SafeWriteDBName_WhenTheNameIsNotAnUpperCaseIdentifier_QuotesIt")
{
    MemoryOutput memory;

    CHECK(memory.SafeName("Emp") == "\"Emp\"");
    CHECK(memory.SafeName("1EMP") == "\"1EMP\"");
    CHECK(memory.SafeName("_EMP") == "\"_EMP\"");
    CHECK(memory.SafeName("MY TABLE") == "\"MY TABLE\"");
    CHECK(memory.SafeName("EMP-1") == "\"EMP-1\"");
    CHECK(memory.SafeName("") == "\"\"");
}

TEST_CASE("SafeWriteDBName_WhenTheNameIsAnotherKindOfKeyword_WritesItUnquoted")
{
    MemoryOutput memory;

    CHECK(memory.SafeName("BEGIN") == "BEGIN");
    CHECK(memory.SafeName("DBMS_OUTPUT") == "DBMS_OUTPUT");
}

TEST_CASE("SafeWriteDBName_WhenTheNameIsAnSqlKeyword_QuotesIt")
{
    MemoryOutput memory;
    MemoryOutput lower(true);

    CHECK(memory.SafeName("DATE") == "\"DATE\"");
    CHECK(lower.SafeName("SELECT") == "\"SELECT\"");
}

TEST_CASE("SafeWriteDBName_WhenTheNameIsPublic_WritesItUnquotedInUpperCase")
{
    MemoryOutput memory;
    MemoryOutput lower(true);

    CHECK(memory.SafeName("PUBLIC") == "PUBLIC");
    CHECK(lower.SafeName("PUBLIC") == "PUBLIC");
}

TEST_CASE("WrittenDBNameLength_WhenTheNameIsQuotedOrNot_CountsTheQuotesWritten")
{
    LoadLanguages();

    CHECK(OraMetaDict::WrittenDBNameLength("EMP") == 3);
    CHECK(OraMetaDict::WrittenDBNameLength("Mixed") == 7);
    CHECK(OraMetaDict::WrittenDBNameLength("DATE") == 6);
    CHECK(OraMetaDict::WrittenDBNameLength("PUBLIC") == 6);
}

TEST_CASE("PutOwnerAndName_WhenTheOwnerIsWanted_WritesOwnerDotName")
{
    MemoryOutput memory;

    memory.Out().PutOwnerAndName("SCOTT", "Emp", true);
    memory.Out().Put(" ");
    memory.Out().PutOwnerAndName(std::string("SCOTT"), std::string("DEPT"), true);

    CHECK(memory.Text() == "SCOTT.\"Emp\" SCOTT.DEPT");
}

TEST_CASE("PutOwnerAndName_WhenTheOwnerIsUnwantedOrEmpty_WritesTheNameOnly")
{
    MemoryOutput memory;

    memory.Out().PutOwnerAndName("SCOTT", "EMP", false);
    memory.Out().Put(" ");
    memory.Out().PutOwnerAndName("", "EMP", true);
    memory.Out().Put(" ");
    memory.Out().PutOwnerAndName(nullptr, "EMP", true);

    CHECK(memory.Text() == "EMP EMP EMP");
}

TEST_CASE("WriteColumns_WhenGivenAVector_WritesOneIndentedColumnPerLineSeparatedByCommas")
{
    MemoryOutput memory;
    const std::vector<std::string> columns{"A", "b", "C"};

    memory.Out().WriteColumns(columns, 2);
    memory.Out().WriteColumns(columns, 1, false);
    memory.Out().Put("x");

    CHECK(memory.Text() == "  A,\n  \"b\",\n  C\n A,\n b,\n C\nx");
}

TEST_CASE("WriteColumns_WhenGivenAList_WritesOneIndentedColumnPerLineSeparatedByCommas")
{
    MemoryOutput memory;
    const std::list<std::string> columns{"A", "b"};

    memory.Out().WriteColumns(columns, 2);
    memory.Out().WriteColumns(columns, 1, false);

    CHECK(memory.Text() == "  A,\n  \"b\"\n A,\n b\n");
}

TEST_CASE("WriteColumns_WhenGivenAMap_QuotesEachColumnUnlessItsRankIsMarkedFalse")
{
    MemoryOutput memory;
    const std::map<int, std::string> columns{{10, "a"}, {20, "b"}, {30, "c"}};
    const std::map<int, bool> safe{{1, false}, {2, true}};

    memory.Out().WriteColumns(columns, 2);
    memory.Out().WriteColumns(columns, 0, safe);

    CHECK(memory.Text() == "  \"a\",\n  \"b\",\n  \"c\"\n\"a\",\nb,\n\"c\"\n");
}

TEST_CASE("WriteSQLString_WhenTheTextHasQuotes_DoublesThemInsideQuotes")
{
    MemoryOutput memory;

    memory.Out().WriteSQLString("abc");
    memory.Out().WriteSQLString("it's 'x'");
    memory.Out().WriteSQLString("");

    CHECK(memory.Text() == "'abc''it''s ''x'''''");
}

TEST_CASE("GetLineCounter_WhenTheCounterIsEnabled_CountsTheLinesWrittenSinceThen")
{
    MemoryOutput memory;
    memory.Out().Put("before\n");

    memory.Out().EnableLineCounter(true);
    memory.Out().Put("a\nb\n\rc");
    memory.Out().Put(std::string("\r\nd"));
    memory.Out().Put("e\nf\n", 2);
    memory.Out().PutLine("g");
    memory.Out().NewLine();

    CHECK(memory.Out().GetLineCounter() == 7);
}

TEST_CASE("EnableLineCounter_WhenDisabled_ResetsTheCounterAndStopsCounting")
{
    MemoryOutput memory;
    memory.Out().EnableLineCounter(true);
    memory.Out().PutLine("a");

    memory.Out().EnableLineCounter(false);
    memory.Out().PutLine("b");
    memory.Out().Put("c\n");
    memory.Out().Put(std::string("d\n"));
    memory.Out().Put("e\n", 2);

    CHECK(memory.Out().GetLineCounter() == 0);
}

TEST_CASE("CountLines_WhenTheTextMixesLineEnds_CountsLfCrAsOneAndCrLfAsTwo")
{
    MemoryOutput memory;

    memory.Out().Put("a\nb\n\rc\r\nd\re");

    CHECK(memory.Out().CountLines() == 5);
}

TEST_CASE("SetLike_WhenCopiedFromAnotherOutput_TakesItsIndentAndNameCase")
{
    MemoryOutput source(true);
    MemoryOutput target;
    source.Out().SetIndent(3);

    target.Out().SetLike(source.Out());
    target.Out().PutIndent();
    target.Out().SafeWriteDBName("EMP");

    CHECK(target.Text() == "   emp");
}

TEST_CASE("SetLowerDBName_WhenChanged_ChangesTheCaseOfTheNextNames")
{
    MemoryOutput memory;

    memory.Out().SetLowerDBName(true);
    memory.Out().SafeWriteDBName("EMP");
    memory.Out().SetLowerDBName(false);
    memory.Out().SafeWriteDBName("EMP");

    CHECK(memory.Text() == "empEMP");
}

TEST_CASE("TrimRight_WhenTheTextEndsWithCharactersOfTheSet_RemovesThem")
{
    MemoryOutput memory;
    memory.Out().Put("abc \n\r \n");

    memory.Out().TrimRight(" \n\r");

    CHECK(memory.Text() == "abc");
    CHECK(memory.Out().GetLength() == 3);
}

TEST_CASE("TrimRight_WhenTheTextEndsWithAnotherCharacter_KeepsTheText")
{
    MemoryOutput memory;
    memory.Out().Put("ab c");

    memory.Out().TrimRight(" \n\r");

    CHECK(memory.Text() == "ab c");
}

TEST_CASE("TrimRight_WhenTheOutputIsEmpty_KeepsItEmpty")
{
    MemoryOutput memory;

    memory.Out().TrimRight(" \n\r");

    CHECK(memory.Out().GetLength() == 0);
}

TEST_CASE("TrimRight_WhenTheWholeTextIsInTheSet_EmptiesTheOutput")
{
    MemoryOutput memory;
    memory.Out().Put(" \n ");

    memory.Out().TrimRight(" \n\r");

    CHECK(memory.Out().GetLength() == 0);
    CHECK(std::string(memory.Out().GetData()).empty());
}

TEST_CASE("OperatorPlusEquals_WhenGivenAnotherOutput_AppendsItsText")
{
    MemoryOutput first;
    MemoryOutput second;
    first.Out().Put("abc");
    second.Out().Put(std::string(50, 'y'));

    first.Out() += second.Out();

    CHECK(first.Text() == "abc" + std::string(50, 'y'));
    CHECK(second.Text() == std::string(50, 'y'));
}

TEST_CASE("Erase_WhenTheOutputHasText_EmptiesItForTheNextText")
{
    MemoryOutput memory;
    memory.Out().Put("abcdef");

    memory.Out().Erase();
    memory.Out().Put("xy");

    CHECK(memory.Text() == "xy");
    CHECK(memory.Out().GetPosition() == 2);
}

TEST_CASE("TextOutputInMEM_WhenDefaultConstructed_IsEmptyAndWritesNamesInLowerCase")
{
    LoadLanguages();
    TextOutputInMEM out;

    CHECK(out.GetLength() == 0);
    out.SafeWriteDBName("EMP");
    CHECK(TextOf(out) == "emp");
}

TEST_CASE("TextOutputInFILE_WhenWrittenTo_WritesTheSameTextAsInMemory")
{
    FileOutput file;
    file.Out().SetIndent(2);

    file.Out().PutLine("a");
    file.Out().Put(std::string("b"));
    file.Out().Put("cde", 2);
    file.Out().NewLine();
    file.Out().PutOwnerAndName("SCOTT", "Emp", true);

    CHECK(file.Text() == "  a\nbcd\nSCOTT.\"Emp\"");
}

TEST_CASE("TextOutputInFILE_GetPosition_WhenWrittenTo_ReturnsTheFileOffset")
{
    FileOutput file;

    file.Out().Put("abcd");

    CHECK(file.Out().GetPosition() == 4);
}

TEST_CASE("TextOutputInFILE_WhenTheCounterIsEnabled_CountsTheLinesWritten")
{
    FileOutput file;
    file.Out().EnableLineCounter(true);

    file.Out().Put("a\nb\n");
    file.Out().Put(std::string("c\n"));
    file.Out().Put("d\ne\n", 2);
    file.Out().NewLine();

    CHECK(file.Out().GetLineCounter() == 5);
}

TEST_CASE("TextOutputInFILE_WhenTheStreamRefusesTheWrite_ThrowsRuntimeError")
{
    LoadLanguages();
    const FilePtr readOnly(std::fopen("/dev/null", "r"), &std::fclose);
    REQUIRE(readOnly != nullptr);
    TextOutputInFILE out(readOnly.get(), false);

    CHECK_THROWS_WITH_AS(out.Put("abc"), "File writing error", std::runtime_error);
}
