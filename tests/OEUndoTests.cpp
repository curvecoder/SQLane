// UndoStack and the undo items, OEUndo.cpp: the stack (groups, undo and redo, the saved position and the
// modified flag, the limits of count and memory, typing appended to the last insert), tried with items of the
// test that record their replays, and the items Storage records, replayed through a storage with the text,
// the line statuses and the context they bring back.
#include "OpenEditor/BlockMode.h"
#include "OpenEditor/DelimitersMap.h"
#include "OpenEditor/OESettings.h"
#include "OpenEditor/OEStorage.h"
#include "OpenEditor/OEUndo.h"
#include "OpenEditor/Position.h"
#include "OpenEditor/Square.h"
#include "OpenEditor/StorageString.h"
#include "TestEditor.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using OpenEditor::EBlockMode;
using OpenEditor::ELineStatus;
using OpenEditor::Position;
using OpenEditor::Square;
using OpenEditor::Storage;
using OpenEditor::UndoBase;
using OpenEditor::UndoContext;
using OpenEditor::UndoStack;

namespace {

// The only places that know how an item enters a stack or a storage, and how a replayed item learns where the
// saved position is.
void PushOnto(UndoStack& stack, std::unique_ptr<UndoBase> item)
{
    stack.Push(std::move(item));
}

void PushInto(Storage& storage, std::unique_ptr<UndoBase> item)
{
    storage.pushInUndoStack(std::move(item));
}

bool IsAboveSaved(const UndoContext& context)
{
    return context.m_aboveSaved;
}

UndoContext UndoIn(Storage& storage)
{
    UndoContext context;
    REQUIRE(storage.Undo(context));
    return context;
}

UndoContext RedoIn(Storage& storage)
{
    UndoContext context;
    REQUIRE(storage.Redo(context));
    return context;
}

// A character typed as a command of the editor types it: in an undo group of its own.
void TypeAt(Storage& storage, wchar_t character, Position at)
{
    const Storage::UndoGroup group(storage);
    storage.Insert(character, at.line, at.column);
}

enum class StepKind : std::uint8_t {
    Modifying,
    NonModifying,
    FailingUndo,
    FailingRedo,
    PushingIntoTheStorage
};

// What the steps of a test did: their replays, in order, and how many of them are alive.
struct StepLog {
    std::vector<std::string> replays;
    int alive = 0;
};

constexpr unsigned stepMemory = 10;

// An item of the test: it records each replay, marked when the saved position is not below it.
class RecordedStep : public UndoBase {
public:
    RecordedStep(StepLog& log, std::string name, StepKind kind)
        : m_log(&log), m_name(std::move(name)), m_kind(kind)
    {
        ++m_log->alive;
    }
    ~RecordedStep() override { --m_log->alive; }
    RecordedStep(const RecordedStep&) = delete;
    RecordedStep& operator=(const RecordedStep&) = delete;
    RecordedStep(RecordedStep&&) = delete;
    RecordedStep& operator=(RecordedStep&&) = delete;

    void Undo(Storage& storage, UndoContext& context) const override { replay("undo", storage, context); }
    void Redo(Storage& storage, UndoContext& context) const override { replay("redo", storage, context); }
    [[nodiscard]] bool Modifying() const override { return m_kind != StepKind::NonModifying; }
    [[nodiscard]] unsigned GetMemUsage() const override { return stepMemory; }

private:
    void replay(const std::string& action, Storage& storage, const UndoContext& context) const
    {
        m_log->replays.push_back(action + ' ' + m_name + (IsAboveSaved(context) ? "" : " [not above saved]"));
        if ((m_kind == StepKind::FailingUndo && action == "undo") ||
            (m_kind == StepKind::FailingRedo && action == "redo")) {
            throw std::runtime_error("replay failed");
        }
        if (m_kind == StepKind::PushingIntoTheStorage) {
            PushInto(storage,
                     std::make_unique<RecordedStep>(*m_log, m_name + " nested", StepKind::Modifying));
        }
    }

    StepLog* m_log;
    std::string m_name;
    StepKind m_kind;
};

// A stack with the storage its replays work on.
class StackFixture {
public:
    void Push(const std::string& name, StepKind kind = StepKind::Modifying)
    {
        PushOnto(m_stack, std::make_unique<RecordedStep>(m_log, name, kind));
    }

    // Each step in its own group, as each command of the editor.
    void PushGroup(const std::string& name, StepKind kind = StepKind::Modifying)
    {
        Push(name, kind);
        m_stack.NextUndoGroup();
    }

    bool Undo()
    {
        UndoContext context;
        return m_stack.Undo(m_storage, context);
    }

    bool Redo()
    {
        UndoContext context;
        return m_stack.Redo(m_storage, context);
    }

    // Whether the storage records again: an item pushed while it replays is dropped.
    bool StorageRecords()
    {
        m_storage.ClearUndo();
        PushInto(m_storage, std::make_unique<RecordedStep>(m_log, "probe", StepKind::NonModifying));
        return m_storage.CanUndo();
    }

    StepLog& Log() { return m_log; }
    UndoStack& Stack() { return m_stack; }

private:
    // Declared first, destroyed last: the items of the stack and of the storage write to it when destroyed.
    StepLog m_log;
    Storage m_storage;
    UndoStack m_stack;
};

using Replays = std::vector<std::string>;

} // namespace

TEST_CASE_FIXTURE(StackFixture, "Undo_WhenTheStackIsEmpty_ReturnsFalseAndLeavesNothingToRedo")
{
    CHECK_FALSE(Undo());
    CHECK_FALSE(Redo());
    CHECK(Stack().IsEmpty());
    CHECK_FALSE(Stack().CanUndo());
    CHECK_FALSE(Stack().CanRedo());
    CHECK_FALSE(Stack().IsDataModified());
}

TEST_CASE_FIXTURE(StackFixture, "Undo_WhenTheLastGroupHasSeveralItems_UndoesThemAllFromTheTop")
{
    PushGroup("a");
    Push("b");
    Push("c");

    CHECK(Undo());

    CHECK(Log().replays == Replays{"undo c", "undo b"});
    CHECK(Stack().CanUndo());
    CHECK(Stack().CanRedo());
}

TEST_CASE_FIXTURE(StackFixture, "Redo_AfterUndoingEverything_RedoesOneGroupAtATimeFromTheBottom")
{
    Push("a");
    PushGroup("b");
    PushGroup("c");
    REQUIRE(Undo());
    REQUIRE(Undo());
    REQUIRE_FALSE(Stack().CanUndo());
    Log().replays.clear();

    CHECK(Redo());
    CHECK(Log().replays == Replays{"redo a", "redo b"});
    CHECK(Redo());
    CHECK(Log().replays == Replays{"redo a", "redo b", "redo c"});
    CHECK_FALSE(Stack().CanRedo());
    CHECK_FALSE(Redo());
}

TEST_CASE_FIXTURE(StackFixture, "Push_AfterAnUndo_DestroysTheUndoneItemsAndLeavesNothingToRedo")
{
    PushGroup("a");
    PushGroup("b");
    PushGroup("c");
    REQUIRE(Undo());
    REQUIRE(Undo());

    PushGroup("d");

    CHECK(Log().alive == 2);
    CHECK_FALSE(Stack().CanRedo());
    Log().replays.clear();
    CHECK(Undo());
    CHECK(Undo());
    CHECK(Log().replays == Replays{"undo d", "undo a"});
}

TEST_CASE_FIXTURE(StackFixture, "Clear_DestroysEveryItem")
{
    PushGroup("a");
    PushGroup("b");
    REQUIRE(Undo());

    Stack().Clear();

    CHECK(Log().alive == 0);
    CHECK(Stack().IsEmpty());
    CHECK_FALSE(Stack().CanUndo());
    CHECK_FALSE(Stack().CanRedo());
}

TEST_CASE("UndoStack_WhenDestroyed_DestroysEveryItem")
{
    StepLog log;
    {
        UndoStack stack;
        PushOnto(stack, std::make_unique<RecordedStep>(log, "a", StepKind::Modifying));
        PushOnto(stack, std::make_unique<RecordedStep>(log, "b", StepKind::NonModifying));
        REQUIRE(log.alive == 2);
    }
    CHECK(log.alive == 0);
}

TEST_CASE("GetCountLimit_OfANewStack_IsAThousandGroupsAndOneMebibyte")
{
    UndoStack stack;

    CHECK(stack.GetCountLimit() == 1000);
    CHECK(stack.GetMemLimit() == 1024U * 1024U);

    stack.SetCountLimit(5);
    stack.SetMemLimit(64);
    CHECK(stack.GetCountLimit() == 5);
    CHECK(stack.GetMemLimit() == 64);
}

TEST_CASE_FIXTURE(StackFixture, "IsDataModified_AfterAModifyingItem_ReturnsTrueUntilItIsUndone")
{
    PushGroup("a");
    CHECK(Stack().IsDataModified());

    REQUIRE(Undo());
    CHECK_FALSE(Stack().IsDataModified());

    REQUIRE(Redo());
    CHECK(Stack().IsDataModified());
}

TEST_CASE_FIXTURE(StackFixture, "IsDataModified_WhenOnlyNonModifyingItemsWereAdded_ReturnsFalse")
{
    PushGroup("cursor", StepKind::NonModifying);
    PushGroup("selection", StepKind::NonModifying);

    CHECK_FALSE(Stack().IsDataModified());
}

TEST_CASE_FIXTURE(StackFixture, "IsDataModified_AroundTheSavedPosition_CountsOnlyTheModifyingItemsInBetween")
{
    PushGroup("a");
    Stack().SetSavedPos();
    CHECK_FALSE(Stack().IsDataModified());

    PushGroup("cursor", StepKind::NonModifying);
    CHECK_FALSE(Stack().IsDataModified());
    PushGroup("b");
    CHECK(Stack().IsDataModified());

    REQUIRE(Undo());
    CHECK_FALSE(Stack().IsDataModified());
    REQUIRE(Undo());
    CHECK_FALSE(Stack().IsDataModified());
    REQUIRE(Undo());
    CHECK(Stack().IsDataModified());
    REQUIRE(Redo());
    CHECK_FALSE(Stack().IsDataModified());
}

TEST_CASE_FIXTURE(StackFixture, "IsDataModified_AfterSetUnconditionallyModified_ReturnsTrueUntilTheNextSave")
{
    PushGroup("a");
    Stack().SetSavedPos();

    Stack().SetUnconditionallyModified();

    CHECK(Stack().IsDataModified());
    REQUIRE(Undo());
    CHECK(Stack().IsDataModified());
    Stack().SetSavedPos();
    CHECK_FALSE(Stack().IsDataModified());
}

TEST_CASE_FIXTURE(StackFixture,
                  "IsDataModified_WhenTheSavedModifyingItemWasDropped_ReturnsTrueAfterUndoingEverything")
{
    PushGroup("a");
    Stack().SetSavedPos();
    REQUIRE(Undo());

    PushGroup("b");
    REQUIRE(Undo());

    CHECK_FALSE(Stack().CanUndo());
    CHECK(Stack().IsDataModified());
}

TEST_CASE_FIXTURE(StackFixture,
                  "IsDataModified_WhenTheDroppedSavedItemWasNotModifying_FollowsTheModifyingItemsLeft")
{
    PushGroup("cursor", StepKind::NonModifying);
    PushGroup("selection", StepKind::NonModifying);
    Stack().SetSavedPos();
    REQUIRE(Undo());

    PushGroup("b");
    CHECK(Stack().IsDataModified());

    REQUIRE(Undo());
    CHECK_FALSE(Stack().IsDataModified());
}

// The saved item, once dropped, must never be taken for a later item: one allocated where it was used to be
// taken for the saved position, and the text read unmodified.
TEST_CASE_FIXTURE(StackFixture, "IsDataModified_WhenAnItemIsPushedAfterTheSavedOneWasDropped_ReturnsTrue")
{
    Push("cursor", StepKind::NonModifying);
    Stack().SetSavedPos();
    REQUIRE(Undo());
    Stack().NextUndoGroup();

    Push("a");
    Push("selection", StepKind::NonModifying);

    CHECK(Stack().IsDataModified());
}

TEST_CASE_FIXTURE(StackFixture, "Undo_WhenNothingIsSaved_ReplaysEveryItemAsAboveTheSavedPosition")
{
    PushGroup("a");
    PushGroup("b");

    REQUIRE(Undo());
    REQUIRE(Undo());

    CHECK(Log().replays == Replays{"undo b", "undo a"});
}

TEST_CASE_FIXTURE(StackFixture, "Undo_AroundTheSavedItem_MarksItAndTheItemsBelowItAsNotAboveIt")
{
    PushGroup("a");
    PushGroup("b");
    Stack().SetSavedPos();
    PushGroup("c");

    REQUIRE(Undo());
    REQUIRE(Undo());
    REQUIRE(Undo());
    REQUIRE(Redo());
    REQUIRE(Redo());
    REQUIRE(Redo());

    CHECK(Log().replays == Replays{"undo c", "undo b [not above saved]", "undo a [not above saved]",
                                   "redo a [not above saved]", "redo b [not above saved]", "redo c"});
}

TEST_CASE_FIXTURE(StackFixture, "Undo_WhenTheSavedItemWasDropped_MarksEveryItemAsNotAboveIt")
{
    PushGroup("a");
    Stack().SetSavedPos();
    REQUIRE(Undo());
    PushGroup("b");
    Log().replays.clear();

    REQUIRE(Undo());
    REQUIRE(Redo());

    CHECK(Log().replays == Replays{"undo b [not above saved]", "redo b [not above saved]"});
}

TEST_CASE_FIXTURE(StackFixture, "Push_WhenTheGroupsExceedTheCountLimit_DropsTheOldestGroup")
{
    Stack().SetCountLimit(2);

    PushGroup("a");
    PushGroup("b");
    PushGroup("c");
    REQUIRE(Log().alive == 3);
    PushGroup("d");

    CHECK(Log().alive == 3);
    CHECK(Undo());
    CHECK(Undo());
    CHECK(Undo());
    CHECK_FALSE(Undo());
    CHECK(Log().replays == Replays{"undo d", "undo c", "undo b"});
}

TEST_CASE_FIXTURE(StackFixture,
                  "IsDataModified_WhenTheLimitDroppedAModifyingItem_ReturnsTrueAfterUndoingEverything")
{
    Stack().SetCountLimit(1);
    PushGroup("a");
    PushGroup("b");
    PushGroup("c");

    REQUIRE(Undo());
    REQUIRE(Undo());

    CHECK_FALSE(Stack().CanUndo());
    CHECK(Stack().IsDataModified());
}

TEST_CASE_FIXTURE(StackFixture,
                  "IsDataModified_WhenTheLimitDroppedOnlyNonModifyingItems_ReturnsFalseAfterUndoing")
{
    Stack().SetCountLimit(1);
    PushGroup("cursor", StepKind::NonModifying);
    PushGroup("a");
    PushGroup("b");

    REQUIRE(Undo());
    REQUIRE(Undo());

    CHECK_FALSE(Stack().CanUndo());
    CHECK_FALSE(Stack().IsDataModified());
}

TEST_CASE_FIXTURE(StackFixture, "Push_WhenTheMemoryExceedsTheLimit_DropsTheOldestGroupWhole")
{
    const unsigned empty = Stack().GetMemUsage();
    Stack().SetMemLimit((3 * stepMemory) + (stepMemory / 2));
    Push("a1");
    PushGroup("a2");
    PushGroup("b");
    REQUIRE(Stack().GetMemUsage() == empty + (3 * stepMemory));

    PushGroup("c");

    CHECK(Stack().GetMemUsage() == empty + (2 * stepMemory));
    CHECK(Log().alive == 2);
    CHECK(Undo());
    CHECK(Undo());
    CHECK_FALSE(Undo());
    CHECK(Log().replays == Replays{"undo c", "undo b"});
}

TEST_CASE_FIXTURE(StackFixture, "Push_WhenTheCurrentGroupAloneExceedsTheMemoryLimit_KeepsItWhole")
{
    Stack().SetMemLimit(stepMemory + (stepMemory / 2));

    Push("a");
    Push("b");
    Push("c");

    CHECK(Log().alive == 3);
    CHECK(Undo());
    CHECK(Log().replays == Replays{"undo c", "undo b", "undo a"});
}

TEST_CASE_FIXTURE(StackFixture, "Undo_WhenAnItemThrows_PropagatesTheErrorAndLetsTheStorageRecordAgain")
{
    PushGroup("a");
    PushGroup("failing", StepKind::FailingUndo);

    CHECK_THROWS_AS(Undo(), std::runtime_error);

    CHECK(Log().replays == Replays{"undo failing"});
    CHECK(Stack().CanUndo());
    CHECK(StorageRecords());
}

TEST_CASE_FIXTURE(StackFixture, "Redo_WhenAnItemThrows_PropagatesTheErrorAndLetsTheStorageRecordAgain")
{
    PushGroup("failing", StepKind::FailingRedo);
    REQUIRE(Undo());
    Log().replays.clear();

    CHECK_THROWS_AS(Redo(), std::runtime_error);

    CHECK(Log().replays == Replays{"redo failing"});
    CHECK(Stack().CanRedo());
    CHECK(StorageRecords());
}

TEST_CASE("PushInUndoStack_WhileTheStorageReplays_DestroysTheItem")
{
    StepLog log;
    TestEditor editor("abc");
    Storage& storage = editor.TextStorage();
    PushInto(storage, std::make_unique<RecordedStep>(log, "a", StepKind::PushingIntoTheStorage));

    UndoIn(storage);

    CHECK(log.replays == Replays{"undo a"});
    CHECK(log.alive == 1);
    CHECK_FALSE(storage.CanUndo());
}

TEST_CASE_FIXTURE(StackFixture, "AppendOnInsert_WhenTheTopItemTakesNoText_ReturnsFalse")
{
    const OpenEditor::DelimitersMap delimiters;
    CHECK_FALSE(Stack().AppendOnInsert(Position{0, 0}, L"x", delimiters));

    PushGroup("a");
    CHECK_FALSE(Stack().AppendOnInsert(Position{0, 0}, L"x", delimiters));
}

// The items Storage records, replayed through it.

TEST_CASE("Insert_ThenUndoAndRedo_RemovesAndTypesTheCharacterAgain")
{
    TestEditor editor("abc");
    Storage& storage = editor.TextStorage();
    TypeAt(storage, L'x', Position{1, 0});
    REQUIRE(editor.Line(0) == L"axbc");
    REQUIRE(storage.GetLineStatus(0) == ELineStatus::Updated);

    const UndoContext undone = UndoIn(storage);

    CHECK(editor.Line(0) == L"abc");
    CHECK(storage.GetLineStatus(0) == ELineStatus::Nothing);
    CHECK(undone.m_position == Position{1, 0});
    CHECK_FALSE(undone.m_onlyStorageAffected);
    CHECK_FALSE(storage.IsModified());

    const UndoContext redone = RedoIn(storage);

    CHECK(editor.Line(0) == L"axbc");
    CHECK(storage.GetLineStatus(0) == ELineStatus::Updated);
    CHECK(redone.m_position == Position{2, 0});
    CHECK(storage.IsModified());
}

TEST_CASE("Insert_WhenTheCharactersFollowEachOtherInOneClass_UndoesThemTogether")
{
    TestEditor editor("abc");
    Storage& storage = editor.TextStorage();
    TypeAt(storage, L'x', Position{1, 0});
    TypeAt(storage, L'y', Position{2, 0});

    UndoIn(storage);

    CHECK(editor.Line(0) == L"abc");
    CHECK_FALSE(storage.CanUndo());
}

TEST_CASE("Insert_WhenTheNextCharacterIsADelimiter_UndoesItAlone")
{
    TestEditor editor("abc");
    Storage& storage = editor.TextStorage();
    TypeAt(storage, L'x', Position{1, 0});
    TypeAt(storage, L' ', Position{2, 0});

    UndoIn(storage);

    CHECK(editor.Line(0) == L"axbc");
    CHECK(storage.CanUndo());
}

TEST_CASE("Insert_WhenTheNextCharacterIsNotAfterTheLastOne_UndoesItAlone")
{
    TestEditor editor("abc");
    Storage& storage = editor.TextStorage();
    TypeAt(storage, L'x', Position{1, 0});
    TypeAt(storage, L'y', Position{1, 0});

    UndoIn(storage);

    CHECK(editor.Line(0) == L"axbc");
}

TEST_CASE("Insert_AfterAnUndo_RecordsANewItem")
{
    TestEditor editor("abc");
    Storage& storage = editor.TextStorage();
    TypeAt(storage, L'x', Position{1, 0});
    TypeAt(storage, L'y', Position{2, 0});
    TypeAt(storage, L' ', Position{3, 0});
    UndoIn(storage);

    TypeAt(storage, L'z', Position{3, 0});
    UndoIn(storage);
    REQUIRE(editor.Line(0) == L"axybc");
    RedoIn(storage);

    CHECK(editor.Line(0) == L"axyzbc");
    CHECK_FALSE(storage.CanRedo());
}

TEST_CASE("Insert_AfterTheTextIsSaved_ReportsTheTextModified")
{
    TestEditor editor("abc");
    Storage& storage = editor.TextStorage();
    TypeAt(storage, L'x', Position{1, 0});
    storage.SetSavedUndoPos();
    REQUIRE_FALSE(storage.IsModified());

    TypeAt(storage, L'y', Position{2, 0});

    CHECK(storage.IsModified());
    UndoIn(storage);
    CHECK(editor.Line(0) == L"axbc");
    CHECK_FALSE(storage.IsModified());
}

TEST_CASE("Undo_WhenTheItemIsTheSavedOne_RestoresTheLineAsRevertedBeforeSaved")
{
    TestEditor editor("abc");
    Storage& storage = editor.TextStorage();
    TypeAt(storage, L'x', Position{1, 0});
    storage.SetSavedUndoPos();
    REQUIRE(storage.GetLineStatus(0) == ELineStatus::UpdatedSaved);

    UndoIn(storage);

    CHECK(storage.GetLineStatus(0) == ELineStatus::RevertedBeforeSaved);
    CHECK(storage.IsModified());

    RedoIn(storage);

    CHECK(storage.GetLineStatus(0) == ELineStatus::UpdatedSaved);
    CHECK_FALSE(storage.IsModified());
}

TEST_CASE("Undo_WhenTheItemIsAboveTheSavedOne_RestoresTheStatusTheLineHad")
{
    TestEditor editor("abc");
    Storage& storage = editor.TextStorage();
    TypeAt(storage, L'x', Position{1, 0});
    storage.SetSavedUndoPos();
    TypeAt(storage, L'y', Position{0, 0});

    UndoIn(storage);

    CHECK(editor.Line(0) == L"axbc");
    CHECK(storage.GetLineStatus(0) == ELineStatus::UpdatedSaved);

    RedoIn(storage);

    CHECK(storage.GetLineStatus(0) == ELineStatus::Updated);
}

TEST_CASE("Overwrite_ThenUndoAndRedo_RestoresAndReplacesTheCharacter")
{
    TestEditor editor("abc");
    Storage& storage = editor.TextStorage();
    storage.Overwrite(L'z', 0, 1);
    REQUIRE(editor.Line(0) == L"azc");

    const UndoContext undone = UndoIn(storage);

    CHECK(editor.Line(0) == L"abc");
    CHECK(storage.GetLineStatus(0) == ELineStatus::Nothing);
    CHECK(undone.m_position == Position{1, 0});

    const UndoContext redone = RedoIn(storage);

    CHECK(editor.Line(0) == L"azc");
    CHECK(redone.m_position == Position{2, 0});
}

TEST_CASE("ReplaceLinePart_ThenUndoAndRedo_RestoresAndReplacesThePart")
{
    TestEditor editor("abcd");
    Storage& storage = editor.TextStorage();
    storage.ReplaceLinePart(0, 1, 3, L"XYZ", 3);
    REQUIRE(editor.Line(0) == L"aXYZd");

    UndoIn(storage);
    CHECK(editor.Line(0) == L"abcd");

    const UndoContext redone = RedoIn(storage);
    CHECK(editor.Line(0) == L"aXYZd");
    CHECK(redone.m_position == Position{4, 0});
}

TEST_CASE("DeleteLinePart_ThenUndoAndRedo_RestoresAndDeletesThePart")
{
    TestEditor editor("abcd");
    Storage& storage = editor.TextStorage();
    storage.DeleteLinePart(0, 1, 3);
    REQUIRE(editor.Line(0) == L"ad");

    const UndoContext undone = UndoIn(storage);

    CHECK(editor.Line(0) == L"abcd");
    CHECK(storage.GetLineStatus(0) == ELineStatus::Nothing);
    CHECK(undone.m_position == Position{3, 0});

    const UndoContext redone = RedoIn(storage);

    CHECK(editor.Line(0) == L"ad");
    CHECK(redone.m_position == Position{1, 0});
}

TEST_CASE("DeleteLine_ThenUndoAndRedo_RestoresAndDeletesTheLine")
{
    TestEditor editor("one\r\ntwo\r\nthree");
    Storage& storage = editor.TextStorage();
    storage.DeleteLine(1);
    REQUIRE(storage.GetLineCount() == 2);

    const UndoContext undone = UndoIn(storage);

    CHECK(storage.GetLineCount() == 3);
    CHECK(editor.Line(1) == L"two");
    CHECK(storage.GetLineStatus(1) == ELineStatus::Nothing);
    CHECK(storage.GetLineStatus(2) == ELineStatus::Nothing);
    CHECK(undone.m_position == Position{0, 1});

    RedoIn(storage);

    CHECK(storage.GetLineCount() == 2);
    CHECK(editor.Line(1) == L"three");
}

TEST_CASE("DeleteLine_WhenUndoneBelowTheSavedPosition_RestoresBothLinesAsRevertedBeforeSaved")
{
    TestEditor editor("one\r\ntwo\r\nthree");
    Storage& storage = editor.TextStorage();
    storage.DeleteLine(1);
    storage.SetSavedUndoPos();

    UndoIn(storage);

    CHECK(storage.GetLineStatus(1) == ELineStatus::RevertedBeforeSaved);
    CHECK(storage.GetLineStatus(2) == ELineStatus::RevertedBeforeSaved);
}

TEST_CASE("SplitLine_ThenUndoAndRedo_MergesAndSplitsTheLineAgain")
{
    TestEditor editor("abcd");
    Storage& storage = editor.TextStorage();
    storage.SplitLine(0, 2);
    REQUIRE(storage.GetLineCount() == 2);

    const UndoContext undone = UndoIn(storage);

    CHECK(storage.GetLineCount() == 1);
    CHECK(editor.Line(0) == L"abcd");
    CHECK(undone.m_position == Position{2, 0});

    RedoIn(storage);

    CHECK(editor.Line(0) == L"ab");
    CHECK(editor.Line(1) == L"cd");
}

TEST_CASE("MergeLines_ThenUndoAndRedo_SplitsAndMergesTheLinesAgain")
{
    TestEditor editor("ab\r\ncd");
    Storage& storage = editor.TextStorage();
    storage.MergeLines(0);
    REQUIRE(editor.Line(0) == L"abcd");

    const UndoContext undone = UndoIn(storage);

    CHECK(editor.Line(0) == L"ab");
    CHECK(editor.Line(1) == L"cd");
    CHECK(storage.GetLineStatus(0) == ELineStatus::Nothing);
    CHECK(storage.GetLineStatus(1) == ELineStatus::Nothing);
    CHECK(undone.m_position == Position{2, 0});

    RedoIn(storage);

    CHECK(storage.GetLineCount() == 1);
    CHECK(editor.Line(0) == L"abcd");
}

TEST_CASE("ExpandLinesTo_ThenUndoAndRedo_RemovesAndAddsTheLinesAgain")
{
    TestEditor editor("abc");
    Storage& storage = editor.TextStorage();
    storage.ExpandLinesTo(3);
    REQUIRE(storage.GetLineCount() == 4);

    const UndoContext undone = UndoIn(storage);

    CHECK(storage.GetLineCount() == 1);
    CHECK(undone.m_position == Position{0, 1});

    RedoIn(storage);

    CHECK(storage.GetLineCount() == 4);
    CHECK(storage.GetLineStatus(3) == ELineStatus::Updated);
}

TEST_CASE("DeleteLines_ThenUndoAndRedo_RestoresAndDeletesTheLines")
{
    TestEditor editor("a\r\nb\r\nc\r\nd");
    Storage& storage = editor.TextStorage();
    storage.DeleteLines(1, 2);
    REQUIRE(storage.GetLineCount() == 2);

    const UndoContext undone = UndoIn(storage);

    CHECK(storage.GetLineCount() == 4);
    CHECK(editor.Line(1) == L"b");
    CHECK(editor.Line(2) == L"c");
    CHECK(storage.GetLineStatus(1) == ELineStatus::Nothing);
    CHECK(storage.GetLineStatus(2) == ELineStatus::Nothing);
    CHECK(undone.m_position == Position{0, 1});

    RedoIn(storage);

    CHECK(storage.GetLineCount() == 2);
    CHECK(editor.Line(1) == L"d");
}

TEST_CASE("DeleteLines_WhenUndoneBelowTheSavedPosition_RestoresTheLinesAsRevertedBeforeSaved")
{
    TestEditor editor("a\r\nb\r\nc\r\nd");
    Storage& storage = editor.TextStorage();
    storage.DeleteLines(1, 2);
    storage.SetSavedUndoPos();

    UndoIn(storage);

    CHECK(storage.GetLineStatus(1) == ELineStatus::RevertedBeforeSaved);
    CHECK(storage.GetLineStatus(2) == ELineStatus::RevertedBeforeSaved);
}

TEST_CASE("Reorder_ThenUndoAndRedo_RestoresAndReordersTheLines")
{
    TestEditor editor("a\r\nb\r\nc\r\nd");
    Storage& storage = editor.TextStorage();
    storage.Reorder(1, std::vector<int>{3, 1, 2});
    REQUIRE(editor.Line(1) == L"d");

    const UndoContext undone = UndoIn(storage);

    CHECK(editor.Line(1) == L"b");
    CHECK(editor.Line(2) == L"c");
    CHECK(editor.Line(3) == L"d");
    CHECK(storage.GetLineStatus(1) == ELineStatus::Nothing);
    CHECK(undone.m_position == Position{0, 1});

    RedoIn(storage);

    CHECK(editor.Line(1) == L"d");
    CHECK(editor.Line(2) == L"b");
    CHECK(editor.Line(3) == L"c");
    CHECK(storage.GetLineStatus(1) == ELineStatus::Updated);
}

TEST_CASE("Reorder_WhenUndoneBelowTheSavedPosition_RestoresTheLinesAsRevertedBeforeSaved")
{
    TestEditor editor("a\r\nb\r\nc");
    Storage& storage = editor.TextStorage();
    storage.Reorder(0, std::vector<int>{1, 0});
    storage.SetSavedUndoPos();

    UndoIn(storage);

    CHECK(editor.Line(0) == L"a");
    CHECK(storage.GetLineStatus(0) == ELineStatus::RevertedBeforeSaved);
    CHECK(storage.GetLineStatus(1) == ELineStatus::RevertedBeforeSaved);
}

TEST_CASE("SetFileFormat_ThenUndoAndRedo_AffectsOnlyTheStorage")
{
    TestEditor editor("abc");
    Storage& storage = editor.TextStorage();
    storage.SetFileFormat(OpenEditor::effUnix);
    REQUIRE(storage.IsUnixFormat());

    const UndoContext undone = UndoIn(storage);

    CHECK_FALSE(storage.IsUnixFormat());
    CHECK(undone.m_onlyStorageAffected);

    const UndoContext redone = RedoIn(storage);

    CHECK(storage.IsUnixFormat());
    CHECK(redone.m_onlyStorageAffected);
}

TEST_CASE("SetCodepage_ThenUndoAndRedo_AffectsOnlyTheStorage")
{
    constexpr int utf8 = 65001;
    constexpr int windows1252 = 1252;
    TestEditor editor("abc");
    Storage& storage = editor.TextStorage();
    REQUIRE(storage.GetCodepage() == utf8);
    storage.SetCodepage(windows1252, true);

    const UndoContext undone = UndoIn(storage);

    CHECK(storage.GetCodepage() == utf8);
    CHECK(undone.m_onlyStorageAffected);

    const UndoContext redone = RedoIn(storage);

    CHECK(storage.GetCodepage() == windows1252);
    CHECK(redone.m_onlyStorageAffected);
}

TEST_CASE("ConvertToCodepage_ThenUndoAndRedo_RestoresAndConvertsTheBytesOfTheLines")
{
    constexpr int windows1252 = 1252;
    TestEditor editor("caf\xc3\xa9");
    Storage& storage = editor.TextStorage();
    storage.ConvertToCodepage(windows1252);
    const char* bytes = nullptr;
    int length = 0;
    storage.GetLineA(0, bytes, length);
    REQUIRE(std::string(bytes, static_cast<std::size_t>(length)) == "caf\xe9");

    const UndoContext undone = UndoIn(storage);

    storage.GetLineA(0, bytes, length);
    CHECK(std::string(bytes, static_cast<std::size_t>(length)) == "caf\xc3\xa9");
    CHECK(editor.Line(0) == L"caf\u00e9");
    CHECK(storage.GetLineStatus(0) == ELineStatus::Nothing);
    CHECK(undone.m_onlyStorageAffected);

    RedoIn(storage);

    storage.GetLineA(0, bytes, length);
    CHECK(std::string(bytes, static_cast<std::size_t>(length)) == "caf\xe9");
    CHECK(storage.GetCodepage() == windows1252);
    CHECK(storage.GetLineStatus(0) == ELineStatus::Updated);
}

TEST_CASE("PushInUndoStack_OfACursorPosition_IsBroughtBackWithoutModifyingTheText")
{
    TestEditor editor("abc");
    Storage& storage = editor.TextStorage();
    storage.PushInUndoStack(Position{2, 0});
    REQUIRE_FALSE(storage.IsModified());

    const UndoContext undone = UndoIn(storage);
    CHECK(undone.m_position == Position{2, 0});

    const UndoContext redone = RedoIn(storage);
    CHECK(redone.m_position == Position{2, 0});
    CHECK_FALSE(storage.IsModified());
}

TEST_CASE("PushInUndoStack_OfASelection_IsBroughtBackWithItsModes")
{
    TestEditor editor("abc\r\ndef");
    Storage& storage = editor.TextStorage();
    const Square selection{Position{1, 0}, Position{2, 1}};
    storage.PushInUndoStack(EBlockMode::Column, true, selection);
    REQUIRE_FALSE(storage.IsModified());

    const UndoContext undone = UndoIn(storage);
    CHECK(undone.m_selMode == EBlockMode::Column);
    CHECK(undone.m_altColumnarMode);
    CHECK(undone.m_selection.start == selection.start);
    CHECK(undone.m_selection.end == selection.end);

    const UndoContext redone = RedoIn(storage);
    CHECK(redone.m_selMode == EBlockMode::Column);
    CHECK(redone.m_selection.end == selection.end);
}

TEST_CASE("UndoContext_WhenNothingIsReplayed_HasNoSelectionModeAndTheTopOfTheText")
{
    const UndoContext context;

    CHECK(context.m_selMode == EBlockMode::Undefined);
    CHECK_FALSE(context.m_altColumnarMode);
    CHECK(context.m_position == Position{0, 0});
    CHECK(context.m_selection.is_empty());
    CHECK_FALSE(context.m_onlyStorageAffected);
}

TEST_CASE("NotificationDisabler_WhenItsChangesAreUndoneAndRedone_LeavesTheNotificationsOn")
{
    TestEditor editor("abc");
    Storage& storage = editor.TextStorage();
    {
        const Storage::UndoGroup group(storage);
        const Storage::NotificationDisabler disabler(&storage);
        storage.Insert(L'x', 0, 1);
    }

    UndoIn(storage);
    REQUIRE(editor.Line(0) == L"abc");
    int repaints = editor.View().RepaintCount();
    storage.Notify_ChangedLines(0, 0);
    CHECK(editor.View().RepaintCount() == repaints + 1);

    RedoIn(storage);
    REQUIRE(editor.Line(0) == L"axbc");
    repaints = editor.View().RepaintCount();
    storage.Notify_ChangedLines(0, 0);
    CHECK(editor.View().RepaintCount() == repaints + 1);
}
