/*
    Copyright (C) 2002,2005 Aleksey Kochetov

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation; either version 2 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program; if not, write to the Free Software
    Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
*/

// 08.11.2003 bug fix, file extension is not recognized properly if it's shorter then 3 chars
// 17.01.2005 (ak) simplified settings class hierarchy
// 17.01.2005 (ak) changed exception handling for suppressing unnecessary bug report
// 2014.05.09 bug fix, template changes are not available in already open files

// The legacy headers included by OESettings.h expect the precompiled header first.
#include "stdafx.h"

#include "OpenEditor/OESettings.h"

#include "OpenEditor/OETemplates.h"
#include "Platform/ExceptionHandling.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <iomanip>
#include <iterator>
#include <locale>
#include <memory>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

// One row of the table of the streamed properties of a settings class: its name and its accessors.
#define OES_SETTING(Owner, N)                                                                                \
    SettingAware<Owner>                                                                                      \
    {                                                                                                        \
        #N, &WriteSetting<&Owner::Get##N>, &ReadSetting<&Owner::Set##N>,                                     \
            &ResetSetting<&Owner::Get##N, &Owner::Set##N>                                                    \
    }

namespace OpenEditor {

namespace {

std::string& KeymapLayouts()
{
    // The full set of the editor library; CSQLToolsApp::InitInstance() replaces it with the layouts SQLane
    // ships. COEGeneralPageTree::BuildTree() parses it into the "Keymap layout" drop down list.
    static std::string layouts{"ConText;Custom;Default;EditPlus2;TextPad;UltraEdit;"};
    return layouts;
}

// The owner and the value type of the accessors of a property.
template <class Accessor> struct AccessorTraits;

template <class O, class V> struct AccessorTraits<const V& (O::*)() const> {
    using Owner = O;
    using Value = V;
};

template <class O, class V> struct AccessorTraits<void (O::*)(const V&, Notify)> {
    using Owner = O;
    using Value = V;
};

void ToText(bool value, std::string& text)
{
    text = value ? "1" : "0";
}

void ToText(int value, std::string& text)
{
    text = std::to_string(value);
}

// Twelve significant digits and a trailing point for a whole number ("20."), as the _gcvt of MSVC wrote the
// settings files; but always a point, whatever the locale of the application.
void ToText(double value, std::string& text)
{
    std::ostringstream stream;
    stream.imbue(std::locale::classic());
    stream << std::setprecision(12) << value;
    text = stream.str();
    if (text.find_first_of(".e") == std::string::npos) {
        text += '.';
    }
}

void ToText(const std::string& value, std::string& text)
{
    text = value;
}

template <class E, std::enable_if_t<std::is_enum_v<E>, int> = 0> void ToText(E value, std::string& text)
{
    text = std::to_string(static_cast<int>(value));
}

// Read as atoi did in the original property binder: a missing value reads as 0, a text that does not start
// with a number as 0.
long ParseNumber(const char* text)
{
    return text == nullptr ? 0L : std::strtol(text, nullptr, 10);
}

void FromText(const char* text, bool& value)
{
    value = ParseNumber(text) != 0;
}

void FromText(const char* text, int& value)
{
    value = static_cast<int>(ParseNumber(text));
}

// Read as atof read it, a text that does not start with a number as 0; but the decimal separator is always a
// point, whatever the locale of the application.
void FromText(const char* text, double& value)
{
    value = 0.0;
    if (text == nullptr) {
        return;
    }
    std::istringstream stream{std::string(text)};
    stream.imbue(std::locale::classic());
    stream >> value;
}

void FromText(const char* text, std::string& value)
{
    value = text == nullptr ? std::string() : std::string(text);
}

template <class E, std::enable_if_t<std::is_enum_v<E>, int> = 0> void FromText(const char* text, E& value)
{
    value = static_cast<E>(ParseNumber(text));
}

// The defaults of a settings class: those of a new instance.
template <class Owner> const Owner& Defaults()
{
    static const Owner defaults;
    return defaults;
}

template <auto Get>
void WriteSetting(const typename AccessorTraits<decltype(Get)>::Owner& settings, std::string& text)
{
    ToText((settings.*Get)(), text);
}

template <auto Set>
void ReadSetting(typename AccessorTraits<decltype(Set)>::Owner& settings, const char* text)
{
    typename AccessorTraits<decltype(Set)>::Value value{};
    FromText(text, value);
    (settings.*Set)(value, Notify::No);
}

template <auto Get, auto Set> void ResetSetting(typename AccessorTraits<decltype(Set)>::Owner& settings)
{
    using Owner = typename AccessorTraits<decltype(Set)>::Owner;
    (settings.*Set)((Defaults<Owner>().*Get)(), Notify::No);
}

template <class Owner, std::size_t Count>
std::vector<const SettingAware<Owner>*> Pointers(const std::array<SettingAware<Owner>, Count>& table)
{
    std::vector<const SettingAware<Owner>*> pointers(Count);
    std::transform(table.begin(), table.end(), pointers.begin(),
                   [](const SettingAware<Owner>& row) { return &row; });
    return pointers;
}

// The order of the rows is the order of the attributes in the settings files.
constexpr std::array<SettingAware<GlobalSettings>, 151> globalSettingsTable{{
    OES_SETTING(GlobalSettings, PrintBlackAndWhite),
    OES_SETTING(GlobalSettings, PrintLineNumbers),
    OES_SETTING(GlobalSettings, PrintHeader),
    OES_SETTING(GlobalSettings, PrintFooter),
    OES_SETTING(GlobalSettings, PrintMarginMeasurement),
    OES_SETTING(GlobalSettings, PrintLeftMargin),
    OES_SETTING(GlobalSettings, PrintRightMargin),
    OES_SETTING(GlobalSettings, PrintTopMargin),
    OES_SETTING(GlobalSettings, PrintBottomMargin),
    OES_SETTING(GlobalSettings, UndoLimit),
    OES_SETTING(GlobalSettings, UndoMemLimit),
    OES_SETTING(GlobalSettings, UndoAfterSaving),
    OES_SETTING(GlobalSettings, TruncateSpaces),
    OES_SETTING(GlobalSettings, CursorBeyondEOL),
    OES_SETTING(GlobalSettings, CursorBeyondEOF),
    OES_SETTING(GlobalSettings, LineNumbers),
    OES_SETTING(GlobalSettings, VisibleSpaces),
    OES_SETTING(GlobalSettings, Ruler),
    OES_SETTING(GlobalSettings, TimestampFormat),
    OES_SETTING(GlobalSettings, EOFMark),
    OES_SETTING(GlobalSettings, UseSmartHome),
    OES_SETTING(GlobalSettings, UseSmartEnd),
    OES_SETTING(GlobalSettings, ColumnMarkers),
    OES_SETTING(GlobalSettings, IndentGuide),
    OES_SETTING(GlobalSettings, BlockKeepMarking),
    OES_SETTING(GlobalSettings, BlockKeepMarkingAfterDragAndDrop),
    OES_SETTING(GlobalSettings, BlockDelAndBSDelete),
    OES_SETTING(GlobalSettings, BlockTypingOverwrite),
    OES_SETTING(GlobalSettings, BlockTabIndent),
    OES_SETTING(GlobalSettings, ColBlockDeleteSpaceAfterMove),
    OES_SETTING(GlobalSettings, ColBlockCursorToStartAfterPaste),
    OES_SETTING(GlobalSettings, ColBlockEditMode),
    OES_SETTING(GlobalSettings, ColInsertRevealLine),
    OES_SETTING(GlobalSettings, MouseSelectionDelimiters),
    OES_SETTING(GlobalSettings, AutoCloseBrackets),
    OES_SETTING(GlobalSettings, AutoCloseBeforeWhitespaceOnly),
    OES_SETTING(GlobalSettings, AutoSurroundQuotes),
    OES_SETTING(GlobalSettings, AutoSurroundBrackets),
    OES_SETTING(GlobalSettings, AutoSurroundPlsqlQuoting),
    OES_SETTING(GlobalSettings, Encoding),
    OES_SETTING(GlobalSettings, AsciiAsUtf8),
    OES_SETTING(GlobalSettings, FileLocking),
    OES_SETTING(GlobalSettings, FileMemMapForBig),
    OES_SETTING(GlobalSettings, FileMemMapThreshold),
    OES_SETTING(GlobalSettings, FileSaveOnSwith),
    OES_SETTING(GlobalSettings, FileDetectChanges),
    OES_SETTING(GlobalSettings, FileReloadChanges),
    OES_SETTING(GlobalSettings, FileAutoscrollAfterReload),
    OES_SETTING(GlobalSettings, FileOverwriteReadonly),
    OES_SETTING(GlobalSettings, FileBackupV2),
    OES_SETTING(GlobalSettings, FileBackupName),
    OES_SETTING(GlobalSettings, FileBackupDirectoryV2),
    OES_SETTING(GlobalSettings, FileBackupSpaceManagment),
    OES_SETTING(GlobalSettings, FileBackupKeepDays),
    OES_SETTING(GlobalSettings, FileBackupFolderMaxSize),
    OES_SETTING(GlobalSettings, WorkspaceAutosaveInterval),
    OES_SETTING(GlobalSettings, WorkspaceAutosaveFileLimit),
    OES_SETTING(GlobalSettings, WorkspaceAutosaveDeleteOnExit),
    OES_SETTING(GlobalSettings, AllowMultipleInstances),
    OES_SETTING(GlobalSettings, NewDocOnStartup),
    OES_SETTING(GlobalSettings, WorkDirFollowsDocument),
    OES_SETTING(GlobalSettings, SaveMainWinPosition),
    OES_SETTING(GlobalSettings, Locale),
    OES_SETTING(GlobalSettings, KeymapLayout),
    OES_SETTING(GlobalSettings, IconStyle),
    OES_SETTING(GlobalSettings, WhiteChrome),
    OES_SETTING(GlobalSettings, WindowBorderColored),
    OES_SETTING(GlobalSettings, WindowBorderColor),
    OES_SETTING(GlobalSettings, SeparatorColor),
    OES_SETTING(GlobalSettings, MDITabsOnTop),
    OES_SETTING(GlobalSettings, MDITabsAutoColor),
    OES_SETTING(GlobalSettings, MDITabsDocumentMenuButton),
    OES_SETTING(GlobalSettings, MDITabsActiveTabCloseButton),
    OES_SETTING(GlobalSettings, MDITabsRectangularLook),
    OES_SETTING(GlobalSettings, MDITabsCtrlTabSwitchesToPrevActive),
    OES_SETTING(GlobalSettings, DefaultClass),
    OES_SETTING(GlobalSettings, FileManagerTooltips),
    OES_SETTING(GlobalSettings, FileManagerPreviewInTooltips),
    OES_SETTING(GlobalSettings, FileManagerPreviewLines),
    OES_SETTING(GlobalSettings, FileManagerShellContexMenuProperties),
    OES_SETTING(GlobalSettings, FileManagerShellContexMenuTortoiseGIT),
    OES_SETTING(GlobalSettings, FileManagerShellContexMenuTortoiseSVN),
    OES_SETTING(GlobalSettings, WorkspaceFileSaveInActiveOnExit),
    OES_SETTING(GlobalSettings, WorkspaceDetectChangesOnOpen),
    OES_SETTING(GlobalSettings, WorkspaceUseRelativePath),
    OES_SETTING(GlobalSettings, WorkspaceShowNameInTitleBar),
    OES_SETTING(GlobalSettings, WorkspaceShowNameInStatusBar),
    OES_SETTING(GlobalSettings, WorkspaceDoNotCloseFilesOnOpen),
    OES_SETTING(GlobalSettings, HistoryRestoreEditorState),
    OES_SETTING(GlobalSettings, HistoryFiles),
    OES_SETTING(GlobalSettings, HistoryWorkspaces),
    OES_SETTING(GlobalSettings, HistoryFilesInRecentMenu),
    OES_SETTING(GlobalSettings, HistoryWorkspacesInRecentMenu),
    OES_SETTING(GlobalSettings, HistoryQSWorkspacesInRecentMenu),
    OES_SETTING(GlobalSettings, HistoryOnlyFileNameInRecentMenu),
    OES_SETTING(GlobalSettings, HistoryOnlyWorkspaceNameInRecentMenu),
    OES_SETTING(GlobalSettings, SyntaxGutter),
    OES_SETTING(GlobalSettings, UnsupportedAsianChars),
    OES_SETTING(GlobalSettings, FindCloseOnDeactivate),
    OES_SETTING(GlobalSettings, FindDisableLivePreview),
    OES_SETTING(GlobalSettings, FmtSimpleStmtEnabled),
    OES_SETTING(GlobalSettings, FmtSimpleStmtMaxLen),
    OES_SETTING(GlobalSettings, FmtSelectShortListEnabled),
    OES_SETTING(GlobalSettings, FmtSelectShortListMaxLen),
    OES_SETTING(GlobalSettings, FmtFromShortListEnabled),
    OES_SETTING(GlobalSettings, FmtFromShortListMaxLen),
    OES_SETTING(GlobalSettings, FmtAlignColumnAliases),
    OES_SETTING(GlobalSettings, FmtBlockShortMaxLen),
    OES_SETTING(GlobalSettings, FmtSelectStmtEnabled),
    OES_SETTING(GlobalSettings, FmtSelectStmtMaxLen),
    OES_SETTING(GlobalSettings, FmtGroupByShortListEnabled),
    OES_SETTING(GlobalSettings, FmtGroupByShortListMaxLen),
    OES_SETTING(GlobalSettings, FmtOrderByShortListEnabled),
    OES_SETTING(GlobalSettings, FmtOrderByShortListMaxLen),
    OES_SETTING(GlobalSettings, FmtSetOpBlankLine),
    OES_SETTING(GlobalSettings, FmtCaseWhenShortMaxLen),
    OES_SETTING(GlobalSettings, FmtReturningMaxLen),
    OES_SETTING(GlobalSettings, FmtReturningMaxItems),
    OES_SETTING(GlobalSettings, FmtLogErrorsMaxLen),
    OES_SETTING(GlobalSettings, FmtAlignSetAssignments),
    OES_SETTING(GlobalSettings, FmtAlignCaseInSet),
    OES_SETTING(GlobalSettings, FmtBrickListEnabled),
    OES_SETTING(GlobalSettings, FmtBrickListMaxLineLen),
    OES_SETTING(GlobalSettings, FmtBrickListMaxLineItems),
    OES_SETTING(GlobalSettings, FmtBrickListMinItems),
    OES_SETTING(GlobalSettings, FmtBrickListLinkedInsert),
    OES_SETTING(GlobalSettings, FmtBrickListLinkedSetOp),
    OES_SETTING(GlobalSettings, FmtPlsqlDeclBlankLineSeparator),
    OES_SETTING(GlobalSettings, FmtPlsqlBlankLineAroundFlowStmts),
    OES_SETTING(GlobalSettings, FmtPlsqlBlankLineAroundSubprograms),
    OES_SETTING(GlobalSettings, FmtPlsqlBlankLineAfterUnitHeader),
    OES_SETTING(GlobalSettings, FmtPlsqlDmlBlankLineSeparator),
    OES_SETTING(GlobalSettings, FmtPlsqlBlankLineBeforeComment),
    OES_SETTING(GlobalSettings, FmtPlsqlIsOnNewLine),
    OES_SETTING(GlobalSettings, FmtPlsqlExpressionMaxLen),
    OES_SETTING(GlobalSettings, FmtPlsqlParamListMaxLen),
    OES_SETTING(GlobalSettings, FmtPlsqlParamListAlignParen),
    OES_SETTING(GlobalSettings, FmtPlsqlConcatMaxLen),
    OES_SETTING(GlobalSettings, FmtPlsqlConcatKeepMixedPairTogether),
    OES_SETTING(GlobalSettings, FmtPlsqlConcatBreakBetweenLiterals),
    OES_SETTING(GlobalSettings, FmtPlsqlEndLineCommentKeepTrailing),
    OES_SETTING(GlobalSettings, FmtPlsqlEndLineCommentMaxCol),
    OES_SETTING(GlobalSettings, PlSqlKeywordNavigation),
    OES_SETTING(GlobalSettings, PlSqlFileMaxTokens),
    OES_SETTING(GlobalSettings, PlSqlFileMaxLines),
    OES_SETTING(GlobalSettings, PlSqlOutlineEnabled),
    OES_SETTING(GlobalSettings, PlSqlOutlineSelectEnabled),
    OES_SETTING(GlobalSettings, PlSqlOutlineSelectOnly),
    OES_SETTING(GlobalSettings, PlSqlOutlineMaxTopItems),
    OES_SETTING(GlobalSettings, PlSqlOutlineFoldingEnabled),
    OES_SETTING(GlobalSettings, PlSqlOutlineFoldingHighlightCurrentRegion),
}};

constexpr std::array<SettingAware<ClassSettings>, 11> classSettingsTable{{
    OES_SETTING(ClassSettings, Name),
    OES_SETTING(ClassSettings, Extensions),
    OES_SETTING(ClassSettings, Language),
    OES_SETTING(ClassSettings, Delimiters),
    OES_SETTING(ClassSettings, TabSpacing),
    OES_SETTING(ClassSettings, IndentSpacing),
    OES_SETTING(ClassSettings, IndentType),
    OES_SETTING(ClassSettings, TabExpand),
    OES_SETTING(ClassSettings, NormalizeKeywords),
    OES_SETTING(ClassSettings, FileCreateAs),
    OES_SETTING(ClassSettings, FilenameTemplate),
}};

std::string ToUpper(std::string_view text)
{
    std::string upper(text);
    std::transform(upper.begin(), upper.end(), upper.begin(),
                   [](char c) { return static_cast<char>(std::toupper(static_cast<unsigned char>(c))); });
    return upper;
}

// Whether the blank separated extensions of the class hold `ext`, whatever the case. The words are compared
// whole
// ("cp" is not in "cpp h"): an extension shorter than three characters was once taken for a prefix.
bool ListsExtension(const ClassSettings& settings, std::string_view ext)
{
    if (ext.empty()) {
        return false;
    }
    const std::string words = ' ' + ToUpper(settings.GetExtensions()) + ' ';
    const std::string word = ' ' + ToUpper(ext) + ' ';
    return words.find(word) != std::string::npos;
}

} // namespace

std::string KeymapLayoutList()
{
    return KeymapLayouts();
}

void SetKeymapLayoutList(std::string_view layouts)
{
    KeymapLayouts() = layouts;
}

/////////////////////////////////////////////////////////////////////////////
// BaseSettings

void BaseSettings::AddSubscriber(SettingsSubscriber* subscriber) const
{
    if (subscriber != nullptr) {
        m_subscribers.insert(subscriber);
    }
}

void BaseSettings::RemoveSubscriber(SettingsSubscriber* subscriber) const noexcept
{
    m_subscribers.erase(subscriber);
}

void BaseSettings::NotifySettingsChanged()
{
    for (SettingsSubscriber* subscriber : m_subscribers) {
        subscriber->OnSettingsChanged();
    }
}

/////////////////////////////////////////////////////////////////////////////
// GlobalSettings, ClassSettings

GlobalSettings::AwareCollection& GlobalSettings::GetAwareCollection()
{
    static AwareCollection awares = Pointers(globalSettingsTable);
    return awares;
}

ClassSettings::AwareCollection& ClassSettings::GetAwareCollection()
{
    static AwareCollection awares = Pointers(classSettingsTable);
    return awares;
}

/////////////////////////////////////////////////////////////////////////////
// Settings

Settings::Settings(const SettingsCatalog& settingsCatalog)
{
    settingsCatalog.InitializeSettings(*this);
    m_globalSettings->AddSubscriber(this);
}

Settings::~Settings()
{
    if (m_globalSettings) {
        m_globalSettings->RemoveSubscriber(this);
    }
    if (m_classSettings) {
        m_classSettings->RemoveSubscriber(this);
    }
}

Settings& Settings::operator=(const Settings& other)
{
    if (this == &other) {
        return *this;
    }
    m_globalSettings->RemoveSubscriber(this);
    m_globalSettings = other.m_globalSettings;
    m_globalSettings->AddSubscriber(this);

    m_classSettings->RemoveSubscriber(this);
    m_classSettings = other.m_classSettings;
    m_classSettings->AddSubscriber(this);

    m_overriddenTabSpacing = other.m_overriddenTabSpacing;
    m_overriddenIndentSpacing = other.m_overriddenIndentSpacing;
    m_overriddenIndentType = other.m_overriddenIndentType;
    m_overriddenTabExpand = other.m_overriddenTabExpand;

    m_TabSpacing = other.m_TabSpacing;
    m_IndentSpacing = other.m_IndentSpacing;
    m_IndentType = other.m_IndentType;
    m_TabExpand = other.m_TabExpand;

    NotifySettingsChanged();
    return *this;
}

void Settings::SetClassSetting(const ClassSettingsPtr& settings, bool notify)
{
    if (m_classSettings) {
        m_classSettings->RemoveSubscriber(this);
    }
    m_classSettings = settings;
    if (m_classSettings) {
        m_classSettings->AddSubscriber(this);
    }
    if (notify && settings) {
        NotifySettingsChanged();
    }
}

/////////////////////////////////////////////////////////////////////////////
// SettingsCatalog

SettingsCatalog::SettingsCatalog(const SettingsCatalog& other)
{
    *this = other;
}

SettingsCatalog& SettingsCatalog::operator=(const SettingsCatalog& other)
{
    if (this == &other) {
        return *this;
    }
    if (!m_classSettingsVector.empty() &&
        m_classSettingsVector.size() != other.m_classSettingsVector.size()) {
        throw Platform::AppException("SettingsCatalog: illegal assigment.");
    }

    *m_globalSettings = *other.m_globalSettings;
    m_templateCollection = other.m_templateCollection;

    if (m_classSettingsVector.empty()) {
        std::transform(other.m_classSettingsVector.begin(), other.m_classSettingsVector.end(),
                       std::back_inserter(m_classSettingsVector), [](const ClassSettingsPtr& settings) {
                           return std::make_shared<ClassSettings>(*settings);
                       });
        return *this;
    }
    for (std::size_t i = 0; i < m_classSettingsVector.size(); ++i) {
        *m_classSettingsVector[i] = *other.m_classSettingsVector[i];
        m_classSettingsVector[i]->NotifySettingsChanged();
    }
    return *this;
}

ClassSettings& SettingsCatalog::CreateClass(const std::string& name)
{
    if (FindClass(name)) {
        throw Platform::AppException("class with name " + name + " already exists.");
    }
    auto settings = std::make_shared<ClassSettings>();
    settings->SetName(name, Notify::No);
    m_classSettingsVector.push_back(settings);
    return *settings;
}

ClassSettings& SettingsCatalog::GetByName(const std::string& name) const
{
    return *FindByName(name);
}

ClassSettingsPtr SettingsCatalog::FindByExt(const std::string& ext, bool useDefault) const
{
    const auto found =
        std::find_if(m_classSettingsVector.begin(), m_classSettingsVector.end(),
                     [&ext](const ClassSettingsPtr& settings) { return ListsExtension(*settings, ext); });
    if (found != m_classSettingsVector.end()) {
        return *found;
    }
    if (!useDefault) {
        throw Platform::AppException("class for extension " + ext + " not found.");
    }
    return m_classSettingsVector.at(0);
}

ClassSettingsPtr SettingsCatalog::FindByName(const std::string& name) const
{
    ClassSettingsPtr settings = FindClass(name);
    if (!settings) {
        throw Platform::AppException("class with name " + name + " not found.");
    }
    return settings;
}

ClassSettingsPtr SettingsCatalog::FindClass(const std::string& name) const
{
    const auto found =
        std::find_if(m_classSettingsVector.begin(), m_classSettingsVector.end(),
                     [&name](const ClassSettingsPtr& settings) { return settings->GetName() == name; });
    return found != m_classSettingsVector.end() ? *found : ClassSettingsPtr();
}

void SettingsCatalog::InitializeSettings(Settings& settings) const
{
    settings.m_globalSettings = m_globalSettings;
    settings.SetClassSetting(GetDefaults(), false);
}

void SettingsCatalog::SetClassSettingsByLang(const std::string& name, Settings& settings) const
{
    settings.SetClassSetting(FindByName(name), true);
}

void SettingsCatalog::SetClassSettingsByExt(const std::string& ext, Settings& settings) const
{
    // bug fix, LanguageSupport is not changed when ClassSettings is set
    settings.SetClassSetting(FindByExt(ext, true), true);
}

TemplatePtr SettingsCatalog::GetTemplateByName(const std::string& name) const
{
    try {
        return GetTemplateCollection().Find(name);
    } catch (const Platform::AppException&) {
        // Find reports an unknown name by throwing: the empty pointer returned tells the caller that no
        // template has this name.
        return {};
    }
}

} // namespace OpenEditor
