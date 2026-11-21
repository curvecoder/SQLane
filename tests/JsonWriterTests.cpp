#include "Common/JsonWriter.h"

#include <doctest/doctest.h>

#include <ios>
#include <ostream>
#include <sstream>
#include <streambuf>
#include <string>

namespace {

// Runs `build` on a writer over a string stream and returns the whole document, the writer flushing it
// in its destructor.
template <typename Build> std::string WriteDocument(int indent, Build build)
{
    std::ostringstream out;
    {
        Common::JsonWriter writer(out, indent);
        build(writer);
    }
    return out.str();
}

std::string Escaped(const std::string& utf8)
{
    std::string out;
    Common::JsonWriter::Escape(utf8, out);
    return out;
}

// A stream buffer that accepts no byte, as a full disk would.
class RejectingBuffer : public std::streambuf {};

// U+FFFD in UTF-8.
std::string ReplacementCharacter()
{
    return "\xEF\xBF\xBD";
}

} // namespace

TEST_CASE("Escape_WhenStringHasShortFormCharacters_UsesTheShortForms")
{
    CHECK(Escaped("\"\\\b\f\n\r\t") == "\\\"\\\\\\b\\f\\n\\r\\t");
}

TEST_CASE("Escape_WhenStringHasOtherControlCharacters_WritesThemAsUnicodeEscapes")
{
    CHECK(Escaped(std::string("\x01\x1F", 2)) == "\\u0001\\u001f");
    CHECK(Escaped(std::string(1, '\0')) == "\\u0000");
}

TEST_CASE("Escape_WhenStringIsPrintableAscii_CopiesItVerbatim")
{
    CHECK(Escaped("abc /~\x7F") == "abc /~\x7F");
}

TEST_CASE("Escape_WhenStringHasValidMultiByteSequences_CopiesThemVerbatim")
{
    CHECK(Escaped("\xC3\xA9") == "\xC3\xA9");
    CHECK(Escaped("\xE2\x82\xAC") == "\xE2\x82\xAC");
}

TEST_CASE("Escape_WhenStringHasLineOrParagraphSeparator_EscapesThem")
{
    CHECK(Escaped("\xE2\x80\xA8\xE2\x80\xA9") == "\\u2028\\u2029");
}

TEST_CASE("Escape_WhenCodePointIsAboveTheBmp_WritesASurrogatePair")
{
    CHECK(Escaped("\xF0\x9F\x98\x80") == "\\ud83d\\ude00");
    CHECK(Escaped("\xF4\x8F\xBF\xBF") == "\\udbff\\udfff");
}

TEST_CASE("Escape_WhenLeadByteIsInvalid_ReplacesEachByteWithTheReplacementCharacter")
{
    CHECK(Escaped("\x80") == ReplacementCharacter());
    CHECK(Escaped("\xC0\xAF") == ReplacementCharacter() + ReplacementCharacter());
    CHECK(Escaped("\xFF"
                  "a") == ReplacementCharacter() + "a");
}

TEST_CASE("Escape_WhenSequenceIsTruncated_ReplacesItWithOneReplacementCharacter")
{
    CHECK(Escaped("\xE2\x82") == ReplacementCharacter());
    CHECK(Escaped("\xE2\x82"
                  "a") == ReplacementCharacter() + "a");
    CHECK(Escaped("\xF0\x9F\x98") == ReplacementCharacter());
}

TEST_CASE("Escape_WhenSequenceIsOverlongSurrogateOrOutOfRange_ReplacesItWithOneReplacementCharacter")
{
    CHECK(Escaped("\xE0\x80\x80") == ReplacementCharacter());
    CHECK(Escaped("\xED\xA0\x80") == ReplacementCharacter());
    CHECK(Escaped("\xF0\x80\x80\x80") == ReplacementCharacter());
    CHECK(Escaped("\xF4\x90\x80\x80") == ReplacementCharacter());
}

TEST_CASE("Escape_WhenStringHoldsTheReplacementCharacter_WritesTheCanonicalBytes")
{
    CHECK(Escaped(ReplacementCharacter()) == ReplacementCharacter());
}

TEST_CASE("Escape_WhenTargetIsNotEmpty_AppendsToIt")
{
    std::string out = "x";

    Common::JsonWriter::Escape("y", out);

    CHECK(out == "xy");
}

TEST_CASE("IsJsonNumber_WhenTextFollowsTheGrammar_ReturnsTrue")
{
    for (const char* number : {"0", "-0", "10", "1.5", "-1.5e10", "1E+2", "1e-2", "0.0", "123456789"}) {
        CAPTURE(number);
        CHECK(Common::JsonWriter::IsJsonNumber(number));
    }
}

TEST_CASE("IsJsonNumber_WhenTextBreaksTheGrammar_ReturnsFalse")
{
    for (const char* text :
         {"", "-", "+1", "01", ".5", "1.", "1.e2", "1e", "1e+", "1x", "--1", "abc", "NaN"}) {
        CAPTURE(text);
        CHECK_FALSE(Common::JsonWriter::IsJsonNumber(text));
    }
}

TEST_CASE("JsonWriter_WhenCompactObject_WritesItOnOneLine")
{
    const std::string json = WriteDocument(-1, [](Common::JsonWriter& w) {
        w.BeginObject();
        w.Key("k");
        w.RawNumber("1");
        w.Key("n");
        w.Null();
        w.Key("s");
        w.String("v");
        w.EndObject();
    });

    CHECK(json == R"({"k":1,"n":null,"s":"v"})");
}

TEST_CASE("JsonWriter_WhenCompactArray_WritesOneElementPerLine")
{
    const std::string json = WriteDocument(-1, [](Common::JsonWriter& w) {
        w.BeginArray();
        w.String("a");
        w.BeginObject();
        w.Key("b");
        w.Null();
        w.EndObject();
        w.EndArray();
    });

    CHECK(json == "[\n\"a\",\n{\"b\":null}\n]");
}

TEST_CASE("JsonWriter_WhenPrettyPrinted_IndentsEachLevel")
{
    const std::string json = WriteDocument(2, [](Common::JsonWriter& w) {
        w.BeginObject();
        w.Key("a");
        w.BeginArray();
        w.RawNumber("1");
        w.RawNumber("2");
        w.EndArray();
        w.Key("b");
        w.String("v");
        w.EndObject();
    });

    CHECK(json == "{\n  \"a\": [\n    1,\n    2\n  ],\n  \"b\": \"v\"\n}");
}

TEST_CASE("JsonWriter_WhenIndentIsZero_BreaksLinesWithoutIndenting")
{
    const std::string json = WriteDocument(0, [](Common::JsonWriter& w) {
        w.BeginObject();
        w.Key("k");
        w.String("v");
        w.EndObject();
    });

    CHECK(json == "{\n\"k\": \"v\"\n}");
}

TEST_CASE("JsonWriter_WhenContainerIsEmpty_ClosesItOnTheSameLine")
{
    const auto emptyContainers = [](Common::JsonWriter& w) {
        w.BeginArray();
        w.BeginObject();
        w.EndObject();
        w.BeginArray();
        w.EndArray();
        w.EndArray();
    };

    CHECK(WriteDocument(-1, emptyContainers) == "[\n{},\n[]\n]");
    CHECK(WriteDocument(2, emptyContainers) == "[\n  {},\n  []\n]");
}

TEST_CASE("JsonWriter_WhenValuesAreAtTheRoot_WritesThemWithoutSeparator")
{
    const std::string json = WriteDocument(-1, [](Common::JsonWriter& w) {
        w.String("x");
        w.Null();
    });

    CHECK(json == "\"x\"null");
}

TEST_CASE("JsonWriter_WhenEndHasNoOpenContainer_IgnoresIt")
{
    const std::string json = WriteDocument(-1, [](Common::JsonWriter& w) {
        w.EndArray();
        w.EndObject();
        w.Null();
    });

    CHECK(json == "null");
}

TEST_CASE("JsonWriter_WhenKeyIsWrittenInAnArray_StillSeparatesTheNextValue")
{
    const std::string json = WriteDocument(-1, [](Common::JsonWriter& w) {
        w.BeginArray();
        w.Key("k");
        w.String("v");
        w.EndArray();
    });

    CHECK(json == "[\n\"k\":,\n\"v\"\n]");
}

TEST_CASE("RawNumber_WhenTextIsNotAJsonNumber_WritesItQuoted")
{
    const std::string json = WriteDocument(-1, [](Common::JsonWriter& w) {
        w.BeginArray();
        w.RawNumber("-1.5e3");
        w.RawNumber("+1");
        w.EndArray();
    });

    CHECK(json == "[\n-1.5e3,\n\"+1\"\n]");
}

TEST_CASE("String_WhenValueNeedsEscaping_WritesTheEscapedForm")
{
    const std::string json = WriteDocument(-1, [](Common::JsonWriter& w) { w.String("a\"b\n"); });

    CHECK(json == "\"a\\\"b\\n\"");
}

TEST_CASE("Flush_WhenBufferIsBelowTheThreshold_IsTheOnlyWayToReachTheStream")
{
    std::ostringstream out;
    Common::JsonWriter writer(out);
    writer.Null();
    const std::string beforeFlush = out.str();

    writer.Flush();

    CHECK(beforeFlush.empty());
    CHECK(out.str() == "null");
    CHECK(writer.good());
}

TEST_CASE("Flush_WhenBufferReachesTheThreshold_WritesWithoutBeingCalled")
{
    std::ostringstream out;
    Common::JsonWriter writer(out);

    writer.String(std::string(9000, 'a'));

    CHECK(out.str() == "\"" + std::string(9000, 'a'));
}

TEST_CASE("Flush_WhenIndentReachesTheThreshold_WritesWithoutBeingCalled")
{
    std::ostringstream out;
    Common::JsonWriter writer(out, 9000);
    writer.BeginArray();

    writer.Null();

    CHECK(out.str() == "[\n" + std::string(9000, ' '));
}

TEST_CASE("Flush_WhenStreamRejectsTheBytes_MarksTheStreamAsFailed")
{
    RejectingBuffer buffer;
    std::ostream out(&buffer);
    Common::JsonWriter writer(out);
    writer.Null();

    writer.Flush();

    CHECK_FALSE(writer.good());
}

TEST_CASE("Flush_WhenStreamHasNoBuffer_DiscardsTheBytesAndReportsFailure")
{
    std::ostream out(nullptr);
    Common::JsonWriter writer(out);
    writer.Null();

    writer.Flush();

    CHECK_FALSE(writer.good());
    CHECK(out.rdbuf() == nullptr);
}

TEST_CASE("JsonWriter_WhenDestroyedOverAStreamThatThrowsOnFailure_KeepsTheFailureInTheStream")
{
    RejectingBuffer buffer;
    std::ostream out(&buffer);
    out.exceptions(std::ios::badbit);

    {
        Common::JsonWriter writer(out);
        writer.Null();
    }

    CHECK(out.bad());
}
