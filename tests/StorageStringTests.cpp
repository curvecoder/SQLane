#include "Common/OEString.h"
#include "Containers/QuickArray.h"
#include "OpenEditor/StorageString.h"

#include <doctest/doctest.h>

#include <string>
#include <type_traits>
#include <utility>

using OpenEditor::StorageStringA;
using OpenEditor::StorageStringW;
using OpenEditor::StringArrayW;
using OpenEditor::Tag;

namespace {

std::wstring TextOf(const StorageStringW& line)
{
    if (line.length() == 0) {
        return {};
    }
    return {line.data(), line.length()};
}

bool IsBlank(const Tag& tag)
{
    return tag.status == 0 && tag.id == 0 && tag.bookmark == 0 && tag.bmkmask == 0;
}

StorageStringW TaggedLine()
{
    StorageStringW line;
    line.assign(L"select 1 from dual");
    line.set_status(OpenEditor::ELineStatus::UpdatedSaved);
    line.tag.id = 0xABCDEF;
    line.tag.bookmark = 9;
    line.tag.bmkmask = 3;
    return line;
}

// The text, status and id that TaggedLine gives.
bool IsTaggedLine(const StorageStringW& line)
{
    return TextOf(line) == L"select 1 from dual" &&
           line.get_status() == OpenEditor::ELineStatus::UpdatedSaved && line.tag.id == 0xABCDEF;
}

// Lines whose texts are the numbers from `first` to `last` - 1.
void AppendNumberedLines(StringArrayW& lines, int first, int last)
{
    for (int i = first; i < last; ++i) {
        lines.append().assign(std::to_wstring(i).c_str());
    }
}

StorageStringW CopyOf(const StorageStringW& line)
{
    return line;
}

} // namespace

// The tag packs a line's status, id and bookmarks in one 32-bit word: a line costs a string plus four bytes.
static_assert(sizeof(Tag) == 4);
static_assert(OpenEditor::STRING_STATUS_SIZE == 2);
static_assert(OpenEditor::STRING_ID_SIZE == 24);
static_assert(OpenEditor::RANDOM_BOOKMARK_SIZE == 4);
static_assert(OpenEditor::BOOKMARK_GROUPS_SIZE == 2);

static_assert(static_cast<int>(OpenEditor::ELineStatus::Nothing) == 0);
static_assert(static_cast<int>(OpenEditor::ELineStatus::Updated) == 1);
static_assert(static_cast<int>(OpenEditor::ELineStatus::UpdatedSaved) == 2);
static_assert(static_cast<int>(OpenEditor::ELineStatus::RevertedBeforeSaved) == 3);
static_assert(static_cast<int>(OpenEditor::EBookmarkGroup::Group1) == 0);
static_assert(static_cast<int>(OpenEditor::EBookmarkGroup::Random) == 1);
static_assert(OpenEditor::BookmarkGroupBit(OpenEditor::EBookmarkGroup::Random) == 2U);

static_assert(std::is_base_of_v<Common::OEString<char>, StorageStringA>);
static_assert(std::is_base_of_v<Common::OEString<wchar_t>, StorageStringW>);
static_assert(std::is_same_v<OpenEditor::StringArrayA, Containers::QuickArray<StorageStringA>>);
static_assert(std::is_same_v<StringArrayW, Containers::QuickArray<StorageStringW>>);

TEST_CASE("StorageString_WhenCreated_IsEmptyWithABlankTag")
{
    const StorageStringW line;

    CHECK(line.length() == 0);
    CHECK(IsBlank(line.tag));
    CHECK(line.get_status() == OpenEditor::ELineStatus::Nothing);
}

TEST_CASE("SetStatus_WhenCalled_ChangesOnlyTheStatusBits")
{
    StorageStringW line = TaggedLine();

    line.set_status(OpenEditor::ELineStatus::RevertedBeforeSaved);

    CHECK(line.get_status() == OpenEditor::ELineStatus::RevertedBeforeSaved);
    CHECK(line.tag.status == 3);
    CHECK(line.tag.id == 0xABCDEF);
    CHECK(line.tag.bookmark == 9);
    CHECK(line.tag.bmkmask == 3);
}

TEST_CASE("GetStatus_WhenEachStatusIsSet_ReturnsIt")
{
    StorageStringW line;

    for (const auto status :
         {OpenEditor::ELineStatus::Nothing, OpenEditor::ELineStatus::Updated,
          OpenEditor::ELineStatus::UpdatedSaved, OpenEditor::ELineStatus::RevertedBeforeSaved}) {
        line.set_status(status);
        CHECK(line.get_status() == status);
    }
}

TEST_CASE("Tag_WhenEachFieldHoldsItsLargestValue_KeepsTheOthers")
{
    StorageStringW line;

    line.tag.id = 0xFFFFFF;
    line.tag.bookmark = 0xF;

    CHECK(line.tag.id == 0xFFFFFF);
    CHECK(line.tag.bookmark == 0xF);
    CHECK(line.tag.status == 0);
    CHECK(line.tag.bmkmask == 0);
}

TEST_CASE("StorageString_WhenCopied_KeepsTextAndTag")
{
    const StorageStringW original = TaggedLine();

    const StorageStringW copy = CopyOf(original);

    CHECK(TextOf(copy) == L"select 1 from dual");
    CHECK(copy.get_status() == OpenEditor::ELineStatus::UpdatedSaved);
    CHECK(copy.tag.id == 0xABCDEF);
    CHECK(copy.tag.bookmark == 9);
    CHECK(copy.tag.bmkmask == 3);
}

TEST_CASE("StorageString_WhenAssigned_ReplacesTextAndTag")
{
    const StorageStringW original = TaggedLine();
    StorageStringW target;
    target.assign(L"old");
    target.tag.id = 7;

    target = original;

    CHECK(TextOf(target) == L"select 1 from dual");
    CHECK(target.get_status() == OpenEditor::ELineStatus::UpdatedSaved);
    CHECK(target.tag.id == 0xABCDEF);
    CHECK(TextOf(original) == L"select 1 from dual");
}

TEST_CASE("StorageString_WhenCopyIsChanged_LeavesTheOriginal")
{
    const StorageStringW original = TaggedLine();
    StorageStringW copy = CopyOf(original);

    copy.append(L'!');
    copy.set_status(OpenEditor::ELineStatus::Updated);

    CHECK(TextOf(original) == L"select 1 from dual");
    CHECK(original.get_status() == OpenEditor::ELineStatus::UpdatedSaved);
    CHECK(TextOf(copy) == L"select 1 from dual!");
}

TEST_CASE("StorageString_WhenMovedFrom_GivesTextAndTagToTheTarget")
{
    StorageStringW source = TaggedLine();

    const StorageStringW target(std::move(source));

    CHECK(TextOf(target) == L"select 1 from dual");
    CHECK(target.get_status() == OpenEditor::ELineStatus::UpdatedSaved);
    CHECK(target.tag.id == 0xABCDEF);
}

TEST_CASE("StringArray_WhenItGrows_KeepsTheTextAndTagOfEachLine")
{
    StringArrayW lines;
    lines.append(TaggedLine());
    AppendNumberedLines(lines, 1, 20);

    CHECK(lines.size() == 20);
    CHECK(IsTaggedLine(lines[0]));
    CHECK(TextOf(lines[19]) == L"19");
}

TEST_CASE("BookmarkGroupBit_WhenGivenEachGroup_ReturnsItsBitInTheMask")
{
    StorageStringW line;

    line.tag.bmkmask = OpenEditor::BookmarkGroupBit(OpenEditor::EBookmarkGroup::Group1);

    CHECK(line.tag.bmkmask == 1);
    CHECK(OpenEditor::BookmarkGroupBit(OpenEditor::EBookmarkGroup::Random) == 2U);
}

TEST_CASE("BookmarkGroupIndex_WhenGivenEachGroup_ReturnsItsCounterIndex")
{
    CHECK(OpenEditor::BookmarkGroupIndex(OpenEditor::EBookmarkGroup::Group1) == 0);
    CHECK(OpenEditor::BookmarkGroupIndex(OpenEditor::EBookmarkGroup::Random) == 1);
    CHECK(OpenEditor::BookmarkGroupIndex(OpenEditor::EBookmarkGroup::Random) <
          OpenEditor::BOOKMARK_GROUPS_SIZE);
}

TEST_CASE("StorageStringA_WhenCopied_KeepsTextAndTag")
{
    StorageStringA original;
    original.assign("abc");
    original.set_status(OpenEditor::ELineStatus::Updated);

    const StorageStringA copy(original);

    CHECK(std::string(copy.data(), copy.length()) == "abc");
    CHECK(copy.get_status() == OpenEditor::ELineStatus::Updated);
}
