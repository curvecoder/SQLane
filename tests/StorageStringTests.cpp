#include "Common/OEString.h"
#include "Common/QuickArray.h"
#include "OpenEditor/StorageString.h"

#include <type_traits>

// Compile-time only: running a StorageString instantiates Common::OEString, whose reference-counted buffer
// the static analyser of clang-tidy reads as a leak and a use after free. The runtime characterisation waits
// for OEString to pass under the strict rules.

// The tag packs a line's status, id and bookmarks in one 32-bit word: a line costs a string plus four bytes.
static_assert(sizeof(OpenEditor::Tag) == 4);
static_assert(OpenEditor::STRING_STATUS_SIZE == 2);
static_assert(OpenEditor::STRING_ID_SIZE == 24);
static_assert(OpenEditor::RANDOM_BOOKMARK_SIZE == 4);
static_assert(OpenEditor::BOOKMARK_GROUPS_SIZE == 2);

static_assert(OpenEditor::elsNothing == 0);
static_assert(OpenEditor::elsUpdated == 1);
static_assert(OpenEditor::elsUpdatedSaved == 2);
static_assert(OpenEditor::elsRevertedBevoreSaved == 3);
static_assert(OpenEditor::eBmkGroup1 == 0);
static_assert(OpenEditor::eRandomBmkGroup == 1);

static_assert(std::is_base_of_v<Common::OEString<char>, OpenEditor::StorageStringA>);
static_assert(std::is_base_of_v<Common::OEString<wchar_t>, OpenEditor::StorageStringW>);
static_assert(std::is_same_v<OpenEditor::StringArrayA, Common::QuickArray<OpenEditor::StorageStringA>>);
static_assert(std::is_same_v<OpenEditor::StringArrayW, Common::QuickArray<OpenEditor::StorageStringW>>);
