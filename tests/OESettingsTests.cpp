// GlobalSettings, ClassSettings, Settings and SettingsCatalog, OESettings.cpp: the defaults and the names
// under which the settings files stream every property, the notification of the subscribers, a document's
// settings built from the global settings and from a class of files (with its own overrides), and the classes
// of files and the templates a settings catalog holds, found by name and by extension, copied and assigned
// back as the settings dialogs do.
#include "OpenEditor/OESettings.h"
#include "Platform/ExceptionHandling.h"

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

using OpenEditor::ClassSettings;
using OpenEditor::ClassSettingsPtr;
using OpenEditor::GlobalSettings;
using OpenEditor::Settings;
using OpenEditor::SettingsCatalog;

namespace {

struct NamedText {
    std::string_view name;
    std::string_view text;
};

// Every property of GlobalSettings, in the order the settings files write them, with its default.
constexpr std::array<NamedText, 151> globalDefaults{{
    {"PrintBlackAndWhite", "0"},
    {"PrintLineNumbers", "1"},
    {"PrintHeader", "&F&b&b&D"},
    {"PrintFooter", "&bPage &p of &P"},
    {"PrintMarginMeasurement", "0"},
    {"PrintLeftMargin", "20."},
    {"PrintRightMargin", "10."},
    {"PrintTopMargin", "10."},
    {"PrintBottomMargin", "10."},
    {"UndoLimit", "1000"},
    {"UndoMemLimit", "1000"},
    {"UndoAfterSaving", "1"},
    {"TruncateSpaces", "1"},
    {"CursorBeyondEOL", "0"},
    {"CursorBeyondEOF", "0"},
    {"LineNumbers", "1"},
    {"VisibleSpaces", "0"},
    {"Ruler", "1"},
    {"TimestampFormat", "yyyy-mm-dd hh24:mi"},
    {"EOFMark", "1"},
    {"UseSmartHome", "1"},
    {"UseSmartEnd", "1"},
    {"ColumnMarkers", "1"},
    {"IndentGuide", "1"},
    {"BlockKeepMarking", "0"},
    {"BlockKeepMarkingAfterDragAndDrop", "1"},
    {"BlockDelAndBSDelete", "1"},
    {"BlockTypingOverwrite", "1"},
    {"BlockTabIndent", "1"},
    {"ColBlockDeleteSpaceAfterMove", "1"},
    {"ColBlockCursorToStartAfterPaste", "1"},
    {"ColBlockEditMode", "1"},
    {"ColInsertRevealLine", "1"},
    {"MouseSelectionDelimiters", ""},
    {"AutoCloseBrackets", "1"},
    {"AutoCloseBeforeWhitespaceOnly", "0"},
    {"AutoSurroundQuotes", "1"},
    {"AutoSurroundBrackets", "1"},
    {"AutoSurroundPlsqlQuoting", "1"},
    {"Encoding", "0"},
    {"AsciiAsUtf8", "1"},
    {"FileLocking", "1"},
    {"FileMemMapForBig", "1"},
    {"FileMemMapThreshold", "2"},
    {"FileSaveOnSwith", "0"},
    {"FileDetectChanges", "1"},
    {"FileReloadChanges", "0"},
    {"FileAutoscrollAfterReload", "1"},
    {"FileOverwriteReadonly", "0"},
    {"FileBackupV2", "2"},
    {"FileBackupName", "<NAME>.~<EXT>"},
    {"FileBackupDirectoryV2", ""},
    {"FileBackupSpaceManagment", "0"},
    {"FileBackupKeepDays", "30"},
    {"FileBackupFolderMaxSize", "50"},
    {"WorkspaceAutosaveInterval", "10"},
    {"WorkspaceAutosaveFileLimit", "10"},
    {"WorkspaceAutosaveDeleteOnExit", "0"},
    {"AllowMultipleInstances", "0"},
    {"NewDocOnStartup", "1"},
    {"WorkDirFollowsDocument", "1"},
    {"SaveMainWinPosition", "1"},
    {"Locale", "English"},
    {"KeymapLayout", "Default"},
    {"IconStyle", "Colour"},
    {"WhiteChrome", "1"},
    {"WindowBorderColored", "1"},
    {"WindowBorderColor", "15714713"},
    {"SeparatorColor", "16114899"},
    {"MDITabsOnTop", "1"},
    {"MDITabsAutoColor", "0"},
    {"MDITabsDocumentMenuButton", "0"},
    {"MDITabsActiveTabCloseButton", "1"},
    {"MDITabsRectangularLook", "0"},
    {"MDITabsCtrlTabSwitchesToPrevActive", "1"},
    {"DefaultClass", "Text"},
    {"FileManagerTooltips", "1"},
    {"FileManagerPreviewInTooltips", "1"},
    {"FileManagerPreviewLines", "10"},
    {"FileManagerShellContexMenuProperties", "1"},
    {"FileManagerShellContexMenuTortoiseGIT", "1"},
    {"FileManagerShellContexMenuTortoiseSVN", "1"},
    {"WorkspaceFileSaveInActiveOnExit", "0"},
    {"WorkspaceDetectChangesOnOpen", "1"},
    {"WorkspaceUseRelativePath", "0"},
    {"WorkspaceShowNameInTitleBar", "1"},
    {"WorkspaceShowNameInStatusBar", "0"},
    {"WorkspaceDoNotCloseFilesOnOpen", "0"},
    {"HistoryRestoreEditorState", "1"},
    {"HistoryFiles", "1000"},
    {"HistoryWorkspaces", "100"},
    {"HistoryFilesInRecentMenu", "6"},
    {"HistoryWorkspacesInRecentMenu", "6"},
    {"HistoryQSWorkspacesInRecentMenu", "6"},
    {"HistoryOnlyFileNameInRecentMenu", "0"},
    {"HistoryOnlyWorkspaceNameInRecentMenu", "1"},
    {"SyntaxGutter", "1"},
    {"UnsupportedAsianChars", "0"},
    {"FindCloseOnDeactivate", "0"},
    {"FindDisableLivePreview", "0"},
    {"FmtSimpleStmtEnabled", "1"},
    {"FmtSimpleStmtMaxLen", "60"},
    {"FmtSelectShortListEnabled", "1"},
    {"FmtSelectShortListMaxLen", "40"},
    {"FmtFromShortListEnabled", "1"},
    {"FmtFromShortListMaxLen", "40"},
    {"FmtAlignColumnAliases", "1"},
    {"FmtBlockShortMaxLen", "60"},
    {"FmtSelectStmtEnabled", "1"},
    {"FmtSelectStmtMaxLen", "60"},
    {"FmtGroupByShortListEnabled", "1"},
    {"FmtGroupByShortListMaxLen", "60"},
    {"FmtOrderByShortListEnabled", "1"},
    {"FmtOrderByShortListMaxLen", "60"},
    {"FmtSetOpBlankLine", "0"},
    {"FmtCaseWhenShortMaxLen", "40"},
    {"FmtReturningMaxLen", "60"},
    {"FmtReturningMaxItems", "5"},
    {"FmtLogErrorsMaxLen", "40"},
    {"FmtAlignSetAssignments", "1"},
    {"FmtAlignCaseInSet", "1"},
    {"FmtBrickListEnabled", "1"},
    {"FmtBrickListMaxLineLen", "80"},
    {"FmtBrickListMaxLineItems", "10"},
    {"FmtBrickListMinItems", "5"},
    {"FmtBrickListLinkedInsert", "1"},
    {"FmtBrickListLinkedSetOp", "1"},
    {"FmtPlsqlDeclBlankLineSeparator", "1"},
    {"FmtPlsqlBlankLineAroundFlowStmts", "1"},
    {"FmtPlsqlBlankLineAroundSubprograms", "1"},
    {"FmtPlsqlBlankLineAfterUnitHeader", "1"},
    {"FmtPlsqlDmlBlankLineSeparator", "1"},
    {"FmtPlsqlBlankLineBeforeComment", "1"},
    {"FmtPlsqlIsOnNewLine", "0"},
    {"FmtPlsqlExpressionMaxLen", "80"},
    {"FmtPlsqlParamListMaxLen", "80"},
    {"FmtPlsqlParamListAlignParen", "0"},
    {"FmtPlsqlConcatMaxLen", "80"},
    {"FmtPlsqlConcatKeepMixedPairTogether", "1"},
    {"FmtPlsqlConcatBreakBetweenLiterals", "1"},
    {"FmtPlsqlEndLineCommentKeepTrailing", "1"},
    {"FmtPlsqlEndLineCommentMaxCol", "120"},
    {"PlSqlKeywordNavigation", "1"},
    {"PlSqlFileMaxTokens", "50000"},
    {"PlSqlFileMaxLines", "3000"},
    {"PlSqlOutlineEnabled", "1"},
    {"PlSqlOutlineSelectEnabled", "1"},
    {"PlSqlOutlineSelectOnly", "0"},
    {"PlSqlOutlineMaxTopItems", "1000"},
    {"PlSqlOutlineFoldingEnabled", "1"},
    {"PlSqlOutlineFoldingHighlightCurrentRegion", "1"},
}};

// Every property of ClassSettings, in the order the settings files write them, with its default.
constexpr std::array<NamedText, 11> classDefaults{{
    {"Name", "Text"},
    {"Extensions", "txt lst log"},
    {"Language", "NONE"},
    {"Delimiters", " \t\'\"\\()[]{}+-*/.,!?;:=><%|@&^"},
    {"TabSpacing", "4"},
    {"IndentSpacing", "4"},
    {"IndentType", "0"},
    {"TabExpand", "0"},
    {"NormalizeKeywords", "0"},
    {"FileCreateAs", "0"},
    {"FilenameTemplate", "Text&n"},
}};

class CountingSubscriber final : public OpenEditor::SettingsSubscriber {
public:
    [[nodiscard]] int Calls() const { return m_calls; }

private:
    void OnSettingsChanged() override { ++m_calls; }

    int m_calls = 0;
};

// The texts the settings files hold for every property of `settings`, as the streamer writes them.
template <class Owner> std::vector<std::string> Texts(const Owner& settings)
{
    std::vector<std::string> texts;
    for (const auto* aware : Owner::GetAwareCollection()) {
        std::string text;
        aware->getAsString(settings, text);
        texts.push_back(text);
    }
    return texts;
}

template <class Owner> std::vector<std::string> Names()
{
    std::vector<std::string> names;
    for (const auto* aware : Owner::GetAwareCollection()) {
        names.push_back(aware->getName());
    }
    return names;
}

template <std::size_t Count> std::vector<std::string> NamesOf(const std::array<NamedText, Count>& table)
{
    std::vector<std::string> names;
    names.reserve(Count);
    for (const NamedText& row : table) {
        names.emplace_back(row.name);
    }
    return names;
}

template <std::size_t Count> std::vector<std::string> TextsOf(const std::array<NamedText, Count>& table)
{
    std::vector<std::string> texts;
    texts.reserve(Count);
    for (const NamedText& row : table) {
        texts.emplace_back(row.text);
    }
    return texts;
}

// Reads `text` into the property `name`, as the streamer reads an attribute of the settings files.
template <class Owner> void Read(Owner& settings, std::string_view name, const char* text)
{
    for (const auto* aware : Owner::GetAwareCollection()) {
        if (aware->getName() == name) {
            aware->setAsString(settings, text);
            return;
        }
    }
    FAIL("no property named " << std::string(name));
}

// Gives the property `name` its default, as the streamer does when the settings files miss its attribute.
template <class Owner> void Reset(Owner& settings, std::string_view name)
{
    for (const auto* aware : Owner::GetAwareCollection()) {
        if (aware->getName() == name) {
            aware->initialize(settings);
            return;
        }
    }
    FAIL("no property named " << std::string(name));
}

template <class Owner> std::string Written(const Owner& settings, std::string_view name)
{
    for (const auto* aware : Owner::GetAwareCollection()) {
        if (aware->getName() == name) {
            std::string text;
            aware->getAsString(settings, text);
            return text;
        }
    }
    FAIL("no property named " << std::string(name));
    return {};
}

// A catalog with three classes of files, as the settings files of the application declare them: the first
// one is the default class.
class ManagerFixture {
public:
    ManagerFixture()
    {
        ClassSettings& text = m_catalog.CreateClass("Text");
        text.SetExtensions("txt lst log");
        text.SetTabSpacing(4);
        ClassSettings& plsql = m_catalog.CreateClass("PL/SQL");
        plsql.SetExtensions("sql pls PKB");
        plsql.SetLanguage("PL/SQL");
        plsql.SetTabSpacing(2);
        plsql.SetIndentSpacing(2);
        ClassSettings& cpp = m_catalog.CreateClass("C++");
        cpp.SetExtensions("cpp h");
        cpp.SetLanguage("C++");
        cpp.SetTabSpacing(8);
    }

    SettingsCatalog& Catalog() { return m_catalog; }
    GlobalSettings& Global() { return *m_catalog.GetGlobalSettings(); }
    ClassSettings& Class(const std::string& name) { return m_catalog.GetByName(name); }

private:
    SettingsCatalog m_catalog;
};

} // namespace

TEST_CASE("GetAwareCollection_WhenTheGlobalSettingsAreTheDefaults_WritesEveryDefaultInTheFileOrder")
{
    const GlobalSettings settings;

    CHECK(Names<GlobalSettings>() == NamesOf(globalDefaults));
    CHECK(Texts(settings) == TextsOf(globalDefaults));
}

TEST_CASE("GetAwareCollection_WhenTheClassSettingsAreInitialized_WritesEveryDefaultInTheFileOrder")
{
    ClassSettings settings;
    for (const auto* aware : ClassSettings::GetAwareCollection()) {
        aware->initialize(settings);
    }

    CHECK(Names<ClassSettings>() == NamesOf(classDefaults));
    CHECK(Texts(settings) == TextsOf(classDefaults));
}

TEST_CASE("SetAsString_WhenABooleanIsRead_TakesAnyNonZeroNumberAsTrue")
{
    GlobalSettings settings;

    Read(settings, "PrintBlackAndWhite", "1");
    const bool one = settings.GetPrintBlackAndWhite();
    Read(settings, "PrintBlackAndWhite", "0");
    const bool zero = settings.GetPrintBlackAndWhite();
    Read(settings, "PrintBlackAndWhite", "2");
    const bool two = settings.GetPrintBlackAndWhite();
    Read(settings, "PrintBlackAndWhite", "yes");
    const bool word = settings.GetPrintBlackAndWhite();

    CHECK(one);
    CHECK_FALSE(zero);
    CHECK(two);
    CHECK_FALSE(word);
}

TEST_CASE("SetAsString_WhenANumberIsRead_ReadsItsLeadingDigits")
{
    GlobalSettings settings;

    Read(settings, "UndoLimit", "42");
    const int plain = settings.GetUndoLimit();
    Read(settings, "UndoLimit", "-7");
    const int negative = settings.GetUndoLimit();
    Read(settings, "UndoLimit", "12px");
    const int suffixed = settings.GetUndoLimit();
    Read(settings, "UndoLimit", "many");
    const int word = settings.GetUndoLimit();

    CHECK(plain == 42);
    CHECK(negative == -7);
    CHECK(suffixed == 12);
    CHECK(word == 0);
}

TEST_CASE("SetAsString_WhenAMarginIsRead_ReadsTheDecimalNumber")
{
    GlobalSettings settings;

    Read(settings, "PrintLeftMargin", "12.5");
    const double fraction = settings.GetPrintLeftMargin();
    Read(settings, "PrintLeftMargin", "20.");
    const double pointOnly = settings.GetPrintLeftMargin();
    Read(settings, "PrintLeftMargin", "margin");
    const double word = settings.GetPrintLeftMargin();

    CHECK(fraction == doctest::Approx(12.5));
    CHECK(pointOnly == doctest::Approx(20.0));
    CHECK(word == doctest::Approx(0.0));
}

TEST_CASE("GetAsString_WhenAMarginHasAFraction_WritesItsDigits")
{
    GlobalSettings settings;
    settings.SetPrintTopMargin(12.25);

    CHECK(Written(settings, "PrintTopMargin") == "12.25");
}

TEST_CASE("SetAsString_WhenATextIsRead_KeepsItAsItIs")
{
    GlobalSettings settings;

    Read(settings, "TimestampFormat", " dd.mm.yyyy ");

    CHECK(settings.GetTimestampFormat() == " dd.mm.yyyy ");
}

TEST_CASE("SetAsString_WhenTheFileFormatIsDefault_ReadsMinusOne")
{
    ClassSettings settings;

    Read(settings, "FileCreateAs", "-1");

    CHECK(settings.GetFileCreateAs() == OpenEditor::EFileFormat::Default);
    CHECK(Written(settings, "FileCreateAs") == "-1");
}

TEST_CASE("SetAsString_WhenTheEncodingIsRead_WritesItBackAsItsNumber")
{
    GlobalSettings settings;

    Read(settings, "Encoding", "2");
    Read(settings, "FileBackupV2", "1");

    CHECK(settings.GetEncoding() == OpenEditor::EFileEncoding::UTF8BOM);
    CHECK(settings.GetFileBackupV2() == OpenEditor::EBackupMode::CurrentDirectory);
    CHECK(Written(settings, "Encoding") == "2");
    CHECK(Written(settings, "FileBackupV2") == "1");
}

TEST_CASE("Initialize_WhenThePropertyWasChanged_GivesItBackItsDefault")
{
    GlobalSettings global;
    ClassSettings settings;
    global.SetUndoLimit(5);
    global.SetPrintHeader("header");
    settings.SetDelimiters(" ");

    Reset(global, "UndoLimit");
    Reset(global, "PrintHeader");
    Reset(settings, "Delimiters");

    CHECK(global.GetUndoLimit() == 1000);
    CHECK(global.GetPrintHeader() == "&F&b&b&D");
    CHECK(settings.GetDelimiters() == classDefaults.at(3).text);
}

TEST_CASE("SetAsString_WhenTheSettingsHaveASubscriber_DoesNotNotifyIt")
{
    GlobalSettings settings;
    CountingSubscriber subscriber;
    settings.AddSubscriber(&subscriber);

    Read(settings, "UndoLimit", "5");
    Reset(settings, "UndoLimit");

    CHECK(subscriber.Calls() == 0);
    settings.RemoveSubscriber(&subscriber);
}

TEST_CASE("Set_WhenNotifyIsNotGiven_NotifiesEverySubscriberOnce")
{
    GlobalSettings settings;
    CountingSubscriber first;
    CountingSubscriber second;
    settings.AddSubscriber(&first);
    settings.AddSubscriber(&second);
    settings.AddSubscriber(&first);

    settings.SetUndoLimit(5);

    CHECK(first.Calls() == 1);
    CHECK(second.Calls() == 1);
    settings.RemoveSubscriber(&first);
    settings.RemoveSubscriber(&second);
}

TEST_CASE("Set_WhenNotifyIsFalse_ChangesTheValueWithoutNotifying")
{
    ClassSettings settings;
    CountingSubscriber subscriber;
    settings.AddSubscriber(&subscriber);

    settings.SetTabSpacing(3, OpenEditor::Notify::No);

    CHECK(settings.GetTabSpacing() == 3);
    CHECK(subscriber.Calls() == 0);
    settings.RemoveSubscriber(&subscriber);
}

TEST_CASE("RemoveSubscriber_WhenTheSubscriberWasAdded_StopsNotifyingIt")
{
    GlobalSettings settings;
    CountingSubscriber subscriber;
    settings.AddSubscriber(&subscriber);

    settings.RemoveSubscriber(&subscriber);
    settings.NotifySettingsChanged();

    CHECK(subscriber.Calls() == 0);
}

TEST_CASE("AddSubscriber_WhenTheSubscriberIsNull_IsIgnored")
{
    GlobalSettings settings;

    settings.AddSubscriber(nullptr);
    settings.RemoveSubscriber(nullptr);

    CHECK_NOTHROW(settings.NotifySettingsChanged());
}

TEST_CASE(
    "CopyAssignment_WhenTheGlobalSettingsAreCopied_TakesTheValuesButNeitherTheSubscribersNorANotification")
{
    GlobalSettings target;
    GlobalSettings source;
    CountingSubscriber targetSubscriber;
    CountingSubscriber sourceSubscriber;
    target.AddSubscriber(&targetSubscriber);
    source.AddSubscriber(&sourceSubscriber);
    source.SetUndoLimit(7, OpenEditor::Notify::No);

    target = source;
    target.NotifySettingsChanged();

    CHECK(target.GetUndoLimit() == 7);
    CHECK(targetSubscriber.Calls() == 1);
    CHECK(sourceSubscriber.Calls() == 0);
    target.RemoveSubscriber(&targetSubscriber);
    source.RemoveSubscriber(&sourceSubscriber);
}

TEST_CASE("CopyConstructor_WhenAClassIsCopied_TakesTheValuesButNotTheSubscribers")
{
    ClassSettings source;
    CountingSubscriber subscriber;
    source.SetName("PL/SQL", OpenEditor::Notify::No);
    source.GetColumnMarkersSet().push_back(80);
    source.AddSubscriber(&subscriber);

    ClassSettings copy(source);
    copy.NotifySettingsChanged();

    CHECK(copy.GetName() == "PL/SQL");
    CHECK(copy.GetColumnMarkersSet() == std::vector<int>{80});
    CHECK(subscriber.Calls() == 0);
    source.RemoveSubscriber(&subscriber);
}

TEST_CASE("SetColumnMarkersSet_WhenNotifyIsNotGiven_NotifiesTheSubscribers")
{
    ClassSettings settings;
    CountingSubscriber subscriber;
    settings.AddSubscriber(&subscriber);

    settings.SetColumnMarkersSet(std::vector<int>{72, 100});

    CHECK(settings.GetColumnMarkersSet() == std::vector<int>{72, 100});
    CHECK(subscriber.Calls() == 1);
    settings.RemoveSubscriber(&subscriber);
}

TEST_CASE("KeymapLayoutList_WhenTheApplicationHasNotReplacedIt_ListsTheLayoutsOfTheEditor")
{
    CHECK(OpenEditor::KeymapLayoutList() == "ConText;Custom;Default;EditPlus2;TextPad;UltraEdit;");
}

TEST_CASE("SetKeymapLayoutList_WhenTheApplicationShipsFewerLayouts_ReplacesTheList")
{
    const std::string editorLayouts = OpenEditor::KeymapLayoutList();

    OpenEditor::SetKeymapLayoutList("Custom;Default;");
    const std::string replaced = OpenEditor::KeymapLayoutList();
    OpenEditor::SetKeymapLayoutList(editorLayouts);

    CHECK(replaced == "Custom;Default;");
}
TEST_CASE("Constructor_WhenTheManagerHasNoClass_ThrowsOutOfRange")
{
    const SettingsCatalog catalog;

    CHECK_THROWS_AS(Settings{catalog}, std::out_of_range);
}

TEST_CASE("Constructor_WhenTheManagerHasClasses_TakesTheFirstClassAndTheGlobalSettings")
{
    ManagerFixture fixture;
    fixture.Global().SetUndoLimit(9, OpenEditor::Notify::No);

    const Settings settings(fixture.Catalog());

    CHECK(settings.GetName() == "Text");
    CHECK(settings.GetTabSpacing() == 4);
    CHECK(settings.GetUndoLimit() == 9);
}

TEST_CASE("NotifySettingsChanged_WhenTheGlobalSettingsChange_NotifiesTheSubscribersOfADocument")
{
    ManagerFixture fixture;
    const Settings settings(fixture.Catalog());
    CountingSubscriber subscriber;
    settings.AddSubscriber(&subscriber);

    fixture.Global().SetUndoLimit(9);
    fixture.Class("Text").SetTabSpacing(6);
    fixture.Class("PL/SQL").SetTabSpacing(6);

    CHECK(subscriber.Calls() == 2);
    CHECK(settings.GetUndoLimit() == 9);
    CHECK(settings.GetTabSpacing() == 6);
    settings.RemoveSubscriber(&subscriber);
}

TEST_CASE("SetTabSpacing_WhenTheDocumentOverridesIt_NoLongerFollowsTheClass")
{
    ManagerFixture fixture;
    Settings settings(fixture.Catalog());
    CountingSubscriber subscriber;
    settings.AddSubscriber(&subscriber);

    settings.SetTabSpacing(3);
    fixture.Class("Text").SetTabSpacing(6, OpenEditor::Notify::No);
    fixture.Class("Text").SetIndentSpacing(5, OpenEditor::Notify::No);

    CHECK(settings.GetTabSpacing() == 3);
    CHECK(settings.GetIndentSpacing() == 5);
    CHECK(subscriber.Calls() == 1);
    settings.RemoveSubscriber(&subscriber);
}

TEST_CASE("SetClassSettingsByLang_WhenTheClassExists_TakesItAndKeepsTheOverrides")
{
    ManagerFixture fixture;
    Settings settings(fixture.Catalog());
    CountingSubscriber subscriber;
    settings.AddSubscriber(&subscriber);
    settings.SetIndentSpacing(7, OpenEditor::Notify::No);

    fixture.Catalog().SetClassSettingsByLang("C++", settings);
    fixture.Class("Text").SetTabSpacing(6);
    fixture.Class("C++").SetTabSpacing(5);

    CHECK(settings.GetName() == "C++");
    CHECK(settings.GetLanguage() == "C++");
    CHECK(settings.GetTabSpacing() == 5);
    CHECK(settings.GetIndentSpacing() == 7);
    CHECK(subscriber.Calls() == 2);
    settings.RemoveSubscriber(&subscriber);
}

TEST_CASE("SetClassSettingsByLang_WhenTheClassIsUnknown_ThrowsAndKeepsTheClass")
{
    ManagerFixture fixture;
    Settings settings(fixture.Catalog());

    CHECK_THROWS_AS(fixture.Catalog().SetClassSettingsByLang("Cobol", settings), Platform::AppException);
    CHECK(settings.GetName() == "Text");
}

TEST_CASE("SetClassSettingsByExt_WhenAClassListsTheExtension_TakesIt")
{
    ManagerFixture fixture;
    Settings settings(fixture.Catalog());

    fixture.Catalog().SetClassSettingsByExt("pkb", settings);

    CHECK(settings.GetName() == "PL/SQL");
}

TEST_CASE("SetClassSettingsByExt_WhenNoClassListsTheExtension_TakesTheDefaultClass")
{
    ManagerFixture fixture;
    Settings settings(fixture.Catalog());
    fixture.Catalog().SetClassSettingsByLang("C++", settings);
    CountingSubscriber subscriber;
    settings.AddSubscriber(&subscriber);

    fixture.Catalog().SetClassSettingsByExt("xyz", settings);

    CHECK(settings.GetName() == "Text");
    CHECK(subscriber.Calls() == 1);
    settings.RemoveSubscriber(&subscriber);
}

TEST_CASE("FindByExt_WhenTheExtensionDiffersInCase_FindsTheClass")
{
    ManagerFixture fixture;

    CHECK(fixture.Catalog().FindByExt("SQL", false)->GetName() == "PL/SQL");
    CHECK(fixture.Catalog().FindByExt("Pkb", false)->GetName() == "PL/SQL");
}

TEST_CASE("FindByExt_WhenTheExtensionIsThePrefixOfAListedOne_DoesNotFindIt")
{
    ManagerFixture fixture;

    CHECK(fixture.Catalog().FindByExt("cp", true)->GetName() == "Text");
    CHECK(fixture.Catalog().FindByExt("h", false)->GetName() == "C++");
    CHECK(fixture.Catalog().FindByExt("t", true)->GetName() == "Text");
}

TEST_CASE("FindByExt_WhenTheExtensionIsEmpty_FindsNoClass")
{
    ManagerFixture fixture;

    CHECK(fixture.Catalog().FindByExt("", true)->GetName() == "Text");
    CHECK_THROWS_AS(static_cast<void>(fixture.Catalog().FindByExt("", false)), Platform::AppException);
}

TEST_CASE("FindByExt_WhenNoClassListsTheExtensionAndNoDefaultIsWanted_Throws")
{
    ManagerFixture fixture;

    CHECK_THROWS_AS(static_cast<void>(fixture.Catalog().FindByExt("xyz", false)), Platform::AppException);
}

TEST_CASE("FindByExt_WhenTwoClassesListTheExtension_FindsTheFirst")
{
    ManagerFixture fixture;
    fixture.Class("C++").SetExtensions("cpp h sql");

    CHECK(fixture.Catalog().FindByExt("sql", false)->GetName() == "PL/SQL");
}

TEST_CASE("FindByName_WhenTheClassIsUnknown_Throws")
{
    ManagerFixture fixture;

    CHECK(fixture.Catalog().FindByName("C++")->GetLanguage() == "C++");
    CHECK_THROWS_AS(static_cast<void>(fixture.Catalog().FindByName("c++")), Platform::AppException);
    CHECK_THROWS_AS(static_cast<void>(fixture.Catalog().GetByName("Cobol")), Platform::AppException);
}

TEST_CASE("CreateClass_WhenTheNameIsNew_AppendsAClassWithTheDefaults")
{
    SettingsCatalog catalog;

    ClassSettings& created = catalog.CreateClass("SQL*Plus");

    CHECK(catalog.GetClassCount() == 1);
    CHECK(&*catalog.GetClassByPos(0) == &created);
    CHECK(created.GetName() == "SQL*Plus");
    CHECK(created.GetExtensions() == "txt lst log");
    CHECK(catalog.GetDefaults()->GetName() == "SQL*Plus");
}

TEST_CASE("CreateClass_WhenTheNameIsTaken_ThrowsAndAddsNothing")
{
    ManagerFixture fixture;

    CHECK_THROWS_AS(fixture.Catalog().CreateClass("PL/SQL"), Platform::AppException);
    CHECK(fixture.Catalog().GetClassCount() == 3);
}

TEST_CASE("GetClassByPos_WhenThePositionIsPastTheLastClass_ThrowsOutOfRange")
{
    ManagerFixture fixture;

    CHECK(fixture.Catalog().GetClassByPos(2)->GetName() == "C++");
    CHECK_THROWS_AS(static_cast<void>(fixture.Catalog().GetClassByPos(3)), std::out_of_range);
    CHECK_THROWS_AS(static_cast<void>(fixture.Catalog().GetClassByPos(-1)), std::out_of_range);
}

TEST_CASE("CopyConstructor_WhenTheManagerIsCopied_CopiesTheGlobalSettingsAndEveryClass")
{
    ManagerFixture fixture;
    fixture.Global().SetUndoLimit(9, OpenEditor::Notify::No);

    const SettingsCatalog copy(fixture.Catalog());
    copy.GetByName("PL/SQL").SetTabSpacing(3, OpenEditor::Notify::No);
    copy.GetGlobalSettings()->SetUndoLimit(4, OpenEditor::Notify::No);

    CHECK(copy.GetClassCount() == 3);
    CHECK(copy.GetByName("PL/SQL").GetTabSpacing() == 3);
    CHECK(fixture.Class("PL/SQL").GetTabSpacing() == 2);
    CHECK(copy.GetGlobalSettings()->GetUndoLimit() == 4);
    CHECK(fixture.Global().GetUndoLimit() == 9);
}

TEST_CASE(
    "CopyAssignment_WhenACopyEditedByADialogIsAssignedBack_UpdatesTheClassesInPlaceAndNotifiesTheDocuments")
{
    ManagerFixture fixture;
    const Settings settings(fixture.Catalog());
    CountingSubscriber subscriber;
    settings.AddSubscriber(&subscriber);
    const ClassSettingsPtr before = fixture.Catalog().GetClassByPos(0);
    const SettingsCatalog edited(fixture.Catalog());
    edited.GetByName("Text").SetTabSpacing(6, OpenEditor::Notify::No);
    edited.GetGlobalSettings()->SetUndoLimit(4, OpenEditor::Notify::No);

    fixture.Catalog() = edited;

    CHECK(fixture.Catalog().GetClassByPos(0) == before);
    CHECK(settings.GetTabSpacing() == 6);
    CHECK(settings.GetUndoLimit() == 4);
    CHECK(subscriber.Calls() == 1);
    settings.RemoveSubscriber(&subscriber);
}

TEST_CASE("CopyAssignment_WhenTheClassCountsDiffer_Throws")
{
    ManagerFixture fixture;
    SettingsCatalog other;
    other.CreateClass("Text");

    CHECK_THROWS_AS(fixture.Catalog() = other, Platform::AppException);
}

TEST_CASE("CopyAssignment_WhenTheDocumentSettingsAreAssigned_TakeTheClassAndTheOverrides")
{
    ManagerFixture fixture;
    Settings source(fixture.Catalog());
    fixture.Catalog().SetClassSettingsByLang("PL/SQL", source);
    source.SetTabExpand(true, OpenEditor::Notify::No);
    Settings target(fixture.Catalog());
    CountingSubscriber subscriber;
    target.AddSubscriber(&subscriber);

    target = source;
    fixture.Class("Text").SetTabSpacing(6);
    fixture.Class("PL/SQL").SetIndentSpacing(5);

    CHECK(target.GetName() == "PL/SQL");
    CHECK(target.GetTabExpand());
    CHECK(target.GetIndentSpacing() == 5);
    CHECK(subscriber.Calls() == 2);
    target.RemoveSubscriber(&subscriber);
}

TEST_CASE("Destructor_WhenTheDocumentSettingsAreDestroyed_UnsubscribesFromTheGlobalSettingsAndTheClass")
{
    ManagerFixture fixture;
    {
        const Settings settings(fixture.Catalog());
    }

    CHECK_NOTHROW(fixture.Global().SetUndoLimit(3));
    CHECK_NOTHROW(fixture.Class("Text").SetTabSpacing(3));
}

TEST_CASE("GetTemplateByName_WhenTheLanguageHasNoTemplate_ReturnsNull")
{
    ManagerFixture fixture;
    const OpenEditor::TemplatePtr added = fixture.Catalog().Add("PL/SQL");

    CHECK(fixture.Catalog().GetTemplateByName("PL/SQL") == added);
    CHECK(fixture.Catalog().GetTemplateByName("C++") == nullptr);
    CHECK(fixture.Catalog().GetTemplateCollection().GetCount() == 1);
}

TEST_CASE("CopyConstructor_WhenTheManagerHasTemplates_CopiesThem")
{
    ManagerFixture fixture;
    fixture.Catalog().Add("PL/SQL");

    const SettingsCatalog copy(fixture.Catalog());

    CHECK(copy.GetTemplateByName("PL/SQL") != nullptr);
}
