#include "OpenEditor/OutlineProducts.h"

#include <doctest/doctest.h>

#include <array>
#include <cstdint>

using OpenEditor::EOutlineItemType;
using OpenEditor::FoldCandidate;
using OpenEditor::IsFoldingOnlyOutlineType;

namespace {

constexpr int Value(EOutlineItemType type)
{
    return static_cast<std::uint8_t>(type);
}

} // namespace

// The values the folding rules and the editor script harness rely on: a new kind is appended, never inserted.
static_assert(Value(EOutlineItemType::Block) == 0);
static_assert(Value(EOutlineItemType::Function) == 1);
static_assert(Value(EOutlineItemType::Procedure) == 2);
static_assert(Value(EOutlineItemType::Package) == 3);
static_assert(Value(EOutlineItemType::PackageBody) == 4);
static_assert(Value(EOutlineItemType::TypeBody) == 5);
static_assert(Value(EOutlineItemType::Type) == 6);
static_assert(Value(EOutlineItemType::TypeMemberFunction) == 7);
static_assert(Value(EOutlineItemType::TypeMemberProcedure) == 8);
static_assert(Value(EOutlineItemType::Select) == 9);
static_assert(Value(EOutlineItemType::FromClause) == 10);
static_assert(Value(EOutlineItemType::WhereClause) == 11);
static_assert(Value(EOutlineItemType::Comment) == 12);
static_assert(Value(EOutlineItemType::If) == 13);
static_assert(Value(EOutlineItemType::Case) == 14);
static_assert(Value(EOutlineItemType::Loop) == 15);
static_assert(Value(EOutlineItemType::Insert) == 16);
static_assert(Value(EOutlineItemType::Update) == 17);
static_assert(Value(EOutlineItemType::Delete) == 18);
static_assert(Value(EOutlineItemType::OpenCursor) == 19);
static_assert(Value(EOutlineItemType::Trigger) == 20);
static_assert(Value(EOutlineItemType::Statement) == 21);
static_assert(Value(EOutlineItemType::Merge) == 22);
static_assert(Value(EOutlineItemType::Unknown) == 23);

TEST_CASE("IsFoldingOnlyOutlineType_WhenBlockCommentOrStatement_IsTrue")
{
    constexpr std::array foldingOnly = {
        EOutlineItemType::Block,      EOutlineItemType::Comment, EOutlineItemType::If,
        EOutlineItemType::Case,       EOutlineItemType::Loop,    EOutlineItemType::Insert,
        EOutlineItemType::Update,     EOutlineItemType::Delete,  EOutlineItemType::Merge,
        EOutlineItemType::OpenCursor, EOutlineItemType::Trigger, EOutlineItemType::Statement,
    };

    for (const EOutlineItemType type : foldingOnly) {
        CHECK(IsFoldingOnlyOutlineType(type));
    }
}

TEST_CASE("IsFoldingOnlyOutlineType_WhenListedInThePane_IsFalse")
{
    constexpr std::array listed = {
        EOutlineItemType::Function,
        EOutlineItemType::Procedure,
        EOutlineItemType::Package,
        EOutlineItemType::PackageBody,
        EOutlineItemType::TypeBody,
        EOutlineItemType::Type,
        EOutlineItemType::TypeMemberFunction,
        EOutlineItemType::TypeMemberProcedure,
        EOutlineItemType::Select,
        EOutlineItemType::FromClause,
        EOutlineItemType::WhereClause,
        EOutlineItemType::Unknown,
    };

    for (const EOutlineItemType type : listed) {
        CHECK_FALSE(IsFoldingOnlyOutlineType(type));
    }
}

TEST_CASE("FoldCandidate_WhenValueInitialized_IsABlockAtTheTopThatTrustsItsRange")
{
    const FoldCandidate candidate{};

    CHECK(candidate.rangeTrusted);
    CHECK(candidate.depth == 0);
    CHECK(candidate.type == EOutlineItemType::Block);
}
