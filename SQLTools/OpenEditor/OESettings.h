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

/*
    28.06.02 new properties have been added
    01.10.02 new properties have been added
    10.01.03 new properties have been added
    29.06.2003 improvement, "Restrict cursor" has been replaced with "Cursor beyond EOL"
               and "Cursor beyond EOF"
    17.01.2005 (ak) simplified settings class hierarchy
    2014.05.09 bug fix, template changes are not available in already open files
*/

#pragma once

#include "Controls/VisualAttributes.h"
#include "OpenEditor/OETemplates.h"

#include <cstdint>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <vector>

// The accessors of a property of the settings. Set notifies the subscribers unless told not to, which lets a
// settings page change several properties and notify once.
#define OES_PROPERTY_ACCESSORS(T, N)                                                                         \
public:                                                                                                      \
    [[nodiscard]] const T& Get##N() const                                                                    \
    {                                                                                                        \
        return m_##N;                                                                                        \
    }                                                                                                        \
    void Set##N(const T& value, Notify notify = Notify::Yes)                                                 \
    {                                                                                                        \
        m_##N = value;                                                                                       \
        if (notify == Notify::Yes) {                                                                         \
            NotifySettingsChanged();                                                                         \
        }                                                                                                    \
    }

// A property of the settings, initialized with its default.
#define OES_PROPERTY(T, N, D)                                                                                \
private:                                                                                                     \
    T m_##N{D};                                                                                              \
    OES_PROPERTY_ACCESSORS(T, N)

// A property of the settings whose default is the default constructed object (an empty text or list).
#define OES_OBJECT_PROPERTY(T, N)                                                                            \
private:                                                                                                     \
    T m_##N;                                                                                                 \
    OES_PROPERTY_ACCESSORS(T, N)

// A property of the global settings, read by a document through its settings.
#define OES_GLOBAL_PROPERTY(T, N)                                                                            \
    [[nodiscard]] const T& Get##N() const                                                                    \
    {                                                                                                        \
        return m_globalSettings->Get##N();                                                                   \
    }

// A property of the class of a document, read by the document through its settings.
#define OES_CLASS_PROPERTY(T, N)                                                                             \
    [[nodiscard]] const T& Get##N() const                                                                    \
    {                                                                                                        \
        return m_classSettings->Get##N();                                                                    \
    }

// A property of the class of a document that the document can override: once set, the document keeps its
// own value whatever its class says.
#define OES_OVERRIDABLE_CLASS_PROPERTY(T, N)                                                                 \
private:                                                                                                     \
    T m_##N{};                                                                                               \
    bool m_overridden##N{false};                                                                             \
                                                                                                             \
public:                                                                                                      \
    [[nodiscard]] const T& Get##N() const                                                                    \
    {                                                                                                        \
        return m_overridden##N ? m_##N : m_classSettings->Get##N();                                          \
    }                                                                                                        \
    void Set##N(const T& value, Notify notify = Notify::Yes)                                                 \
    {                                                                                                        \
        m_##N = value;                                                                                       \
        m_overridden##N = true;                                                                              \
        if (notify == Notify::Yes) {                                                                         \
            NotifySettingsChanged();                                                                         \
        }                                                                                                    \
    }

namespace OpenEditor {
// The legacy sources of the editor name these without their namespace.
using Controls::VisualAttribute;
using Controls::VisualAttributeOption;
using Controls::VisualAttributesSet;
using std::set;
using std::shared_ptr;
using std::string;
using std::vector;

class GlobalSettings;
class ClassSettings;
class SettingsCatalog;

using GlobalSettingsPtr = std::shared_ptr<GlobalSettings>;
using ClassSettingsPtr = std::shared_ptr<ClassSettings>;
using ClassSettingsVector = std::vector<ClassSettingsPtr>;

// The values are those the settings files hold: they must not change.
enum class EFileEncoding : std::uint8_t { ANSI = 0, UTF8 = 1, UTF8BOM = 2, UTF16BOM = 3 };
// Default leaves the line ends of a file as they were read; a new file then takes the format of its class.
enum class EFileFormat : std::int8_t { Default = -1, Dos = 0, Unix = 1, Mac = 2 };
enum class EBackupMode : std::uint8_t { None = 0, CurrentDirectory = 1, BackupDirectory = 2 };

// Whether a setter tells the subscribers of the settings. A settings page sets every property with No, then
// notifies once.
enum class Notify : std::uint8_t { No, Yes };

// The semicolon delimited list of keymap layouts the "Editor::General" settings page offers in its "Keymap
// layout" drop down. The editor library defaults to its full set; the application replaces it at startup with
// the layouts it ships (CSQLToolsApp::InitInstance). It lives here, and not on the settings page that shows
// it, so that the page and the code that sets the list do not have to know each other.
[[nodiscard]] std::string KeymapLayoutList();
void SetKeymapLayoutList(std::string_view layouts);

// Told by the settings it subscribed to when they change.
class SettingsSubscriber {
    friend class BaseSettings;

protected:
    SettingsSubscriber() = default;
    SettingsSubscriber(const SettingsSubscriber&) = default;
    SettingsSubscriber& operator=(const SettingsSubscriber&) = default;
    SettingsSubscriber(SettingsSubscriber&&) = default;
    SettingsSubscriber& operator=(SettingsSubscriber&&) = default;
    ~SettingsSubscriber() = default;

private:
    virtual void OnSettingsChanged() = 0;
};

// Settings that tell their subscribers when they change. A copy takes the values, not the subscribers: they
// subscribed to the original. The settings are not moved: the subscribers hold the address of the original.
class BaseSettings {
public:
    BaseSettings() = default;
    BaseSettings(const BaseSettings& /*other*/) {}
    BaseSettings& operator=(const BaseSettings& other)
    {
        if (this != &other) {
            // The subscribers stay: they follow this object, not `other`.
        }
        return *this;
    }
    BaseSettings(BaseSettings&&) = delete;
    BaseSettings& operator=(BaseSettings&&) = delete;
    virtual ~BaseSettings() = default;

    // A subscriber added twice is told once; a null subscriber is ignored.
    void AddSubscriber(SettingsSubscriber* subscriber) const;
    void RemoveSubscriber(SettingsSubscriber* subscriber) const noexcept;
    void NotifySettingsChanged();

private:
    // Mutable: a document subscribes to settings it only reads.
    mutable std::set<SettingsSubscriber*> m_subscribers;
};

// One property of a settings object, read and written by its name in the settings files. The method names are
// those SettingsXmlStreamer::readAwareness and writeAwareness call on every element of GetAwareCollection().
template <class Owner> class SettingAware {
public:
    using Writer = void (*)(const Owner&, std::string&);
    using Reader = void (*)(Owner&, const char*);
    using Resetter = void (*)(Owner&);

    constexpr SettingAware(std::string_view name, Writer write, Reader read, Resetter reset) noexcept
        : m_name(name), m_write(write), m_read(read), m_reset(reset)
    {
    }

    [[nodiscard]] std::string getName() const { return std::string(m_name); }
    // Gives the property its default, when the settings file does not have it. Notifies no subscriber.
    void initialize(Owner& settings) const { m_reset(settings); }
    void getAsString(const Owner& settings, std::string& text) const { m_write(settings, text); }
    // Notifies no subscriber: the settings are read before anybody follows them.
    void setAsString(Owner& settings, const char* text) const { m_read(settings, text); }

private:
    std::string_view m_name;
    Writer m_write;
    Reader m_read;
    Resetter m_reset;
};

// The settings shared by every document.
class GlobalSettings : public BaseSettings {
public:
    using AwareCollection = const std::vector<const SettingAware<GlobalSettings>*>;
    using AwareCollectionIterator = AwareCollection::const_iterator;

    // Every streamed property, in the order of the attributes of the settings files.
    static AwareCollection& GetAwareCollection();

    OES_PROPERTY(bool, PrintBlackAndWhite, false)
    OES_PROPERTY(bool, PrintLineNumbers, true)
    OES_PROPERTY(std::string, PrintHeader, "&F&b&b&D")
    OES_PROPERTY(std::string, PrintFooter, "&bPage &p of &P")
    OES_PROPERTY(int, PrintMarginMeasurement, 0)
    OES_PROPERTY(double, PrintLeftMargin, 20.0)
    OES_PROPERTY(double, PrintRightMargin, 10.0)
    OES_PROPERTY(double, PrintTopMargin, 10.0)
    OES_PROPERTY(double, PrintBottomMargin, 10.0)

    OES_PROPERTY(int, UndoLimit, 1000)
    OES_PROPERTY(int, UndoMemLimit, 1000) // kb
    OES_PROPERTY(bool, UndoAfterSaving, true)
    OES_PROPERTY(bool, TruncateSpaces, true)
    OES_PROPERTY(bool, CursorBeyondEOL, false)
    OES_PROPERTY(bool, CursorBeyondEOF, false)
    OES_PROPERTY(bool, LineNumbers, true)
    OES_PROPERTY(bool, VisibleSpaces, false)
    OES_PROPERTY(bool, Ruler, true)
    OES_PROPERTY(std::string, TimestampFormat, "yyyy-mm-dd hh24:mi")
    OES_PROPERTY(bool, EOFMark, true)
    OES_PROPERTY(bool, UseSmartHome, true)
    OES_PROPERTY(bool, UseSmartEnd, true)
    OES_PROPERTY(bool, ColumnMarkers, true)
    OES_PROPERTY(bool, IndentGuide, true)

    OES_PROPERTY(bool, BlockKeepMarking, false)
    OES_PROPERTY(bool, BlockKeepMarkingAfterDragAndDrop, true)
    OES_PROPERTY(bool, BlockDelAndBSDelete, true)
    OES_PROPERTY(bool, BlockTypingOverwrite, true)
    OES_PROPERTY(bool, BlockTabIndent, true)
    OES_PROPERTY(bool, ColBlockDeleteSpaceAfterMove, true)
    OES_PROPERTY(bool, ColBlockCursorToStartAfterPaste, true)
    OES_PROPERTY(bool, ColBlockEditMode, true)
    OES_PROPERTY(bool, ColInsertRevealLine, true)
    OES_OBJECT_PROPERTY(std::string, MouseSelectionDelimiters)

    OES_PROPERTY(bool, AutoCloseBrackets, true)
    OES_PROPERTY(bool, AutoCloseBeforeWhitespaceOnly, false)
    OES_PROPERTY(bool, AutoSurroundQuotes, true)
    OES_PROPERTY(bool, AutoSurroundBrackets, true)
    // PL/SQL-aware stream surround (spec "Editor Auto-closing and Auto-surround", §2.4 / §3.12, D7).
    // Independent of the two above: when on, it *replaces* their gate for the ' / { / [ keys in languages
    // with AlternativeQuotes.
    OES_PROPERTY(bool, AutoSurroundPlsqlQuoting, true)

    OES_PROPERTY(EFileEncoding, Encoding, EFileEncoding::ANSI)
    OES_PROPERTY(bool, AsciiAsUtf8, true)

    OES_PROPERTY(bool, FileLocking, true)
    OES_PROPERTY(bool, FileMemMapForBig, true)
    OES_PROPERTY(int, FileMemMapThreshold, 2)
    OES_PROPERTY(bool, FileSaveOnSwith, false)
    OES_PROPERTY(bool, FileDetectChanges, true)
    OES_PROPERTY(bool, FileReloadChanges, false)
    OES_PROPERTY(bool, FileAutoscrollAfterReload, true)
    OES_PROPERTY(bool, FileOverwriteReadonly, false)
    OES_PROPERTY(EBackupMode, FileBackupV2, EBackupMode::BackupDirectory)
    OES_PROPERTY(std::string, FileBackupName, "<NAME>.~<EXT>")
    OES_OBJECT_PROPERTY(std::string, FileBackupDirectoryV2)
    OES_PROPERTY(bool, FileBackupSpaceManagment, false)
    OES_PROPERTY(int, FileBackupKeepDays, 30)
    OES_PROPERTY(int, FileBackupFolderMaxSize, 50)
    OES_PROPERTY(int, WorkspaceAutosaveInterval, 10)
    OES_PROPERTY(int, WorkspaceAutosaveFileLimit, 10)
    OES_PROPERTY(bool, WorkspaceAutosaveDeleteOnExit, false)

    OES_PROPERTY(bool, AllowMultipleInstances, false)
    OES_PROPERTY(bool, NewDocOnStartup, true)
    OES_PROPERTY(bool, WorkDirFollowsDocument, true)
    OES_PROPERTY(bool, SaveMainWinPosition, true)
    OES_PROPERTY(std::string, Locale, "English")
    OES_PROPERTY(std::string, KeymapLayout, "Default")
    // The name of an IconStyle (App/IconStyle.h), kept as text so that a name this version does not know
    // is not lost when the settings are written back.
    OES_PROPERTY(std::string, IconStyle, "Colour")
    // The menus, toolbars, panes and tab strips on a white ground instead of the system button face
    // (App/FlatVisualStyle), read once at startup.
    OES_PROPERTY(bool, WhiteChrome, true)
    // The 1-pixel border Windows 11 draws around the main window, in WindowBorderColor (a COLORREF, by
    // default the light blue RGB(153, 201, 239)) instead of the system colour; read once at startup.
    OES_PROPERTY(bool, WindowBorderColored, true)
    OES_PROPERTY(int, WindowBorderColor, 0xEFC999)
    // The thin rules of the white chrome: borders of the panes and views, separators of the toolbars, the
    // edge of the editor margin and of the grid headers. A COLORREF, by default the pale blue
    // RGB(211, 228, 245); read once at startup.
    OES_PROPERTY(int, SeparatorColor, 0xF5E4D3)
    OES_PROPERTY(bool, MDITabsOnTop, true)
    OES_PROPERTY(bool, MDITabsAutoColor, false)
    OES_PROPERTY(bool, MDITabsDocumentMenuButton, false)
    OES_PROPERTY(bool, MDITabsActiveTabCloseButton, true)
    OES_PROPERTY(bool, MDITabsRectangularLook, false)
    OES_PROPERTY(bool, MDITabsCtrlTabSwitchesToPrevActive, true)

    OES_PROPERTY(std::string, DefaultClass, "Text")

    OES_PROPERTY(bool, FileManagerTooltips, true)
    OES_PROPERTY(bool, FileManagerPreviewInTooltips, true)
    OES_PROPERTY(int, FileManagerPreviewLines, 10)
    OES_PROPERTY(bool, FileManagerShellContexMenuProperties, true)
    OES_PROPERTY(bool, FileManagerShellContexMenuTortoiseGIT, true)
    OES_PROPERTY(bool, FileManagerShellContexMenuTortoiseSVN, true)

    OES_PROPERTY(bool, WorkspaceFileSaveInActiveOnExit, false)
    OES_PROPERTY(bool, WorkspaceDetectChangesOnOpen, true)
    OES_PROPERTY(bool, WorkspaceUseRelativePath, false)
    OES_PROPERTY(bool, WorkspaceShowNameInTitleBar, true)
    OES_PROPERTY(bool, WorkspaceShowNameInStatusBar, false)
    OES_PROPERTY(bool, WorkspaceDoNotCloseFilesOnOpen, false) // hidden, not for all

    OES_PROPERTY(bool, HistoryRestoreEditorState, true)
    OES_PROPERTY(int, HistoryFiles, 1000)
    OES_PROPERTY(int, HistoryWorkspaces, 100)
    OES_PROPERTY(int, HistoryFilesInRecentMenu, 6)
    OES_PROPERTY(int, HistoryWorkspacesInRecentMenu, 6)
    OES_PROPERTY(int, HistoryQSWorkspacesInRecentMenu, 6)
    OES_PROPERTY(bool, HistoryOnlyFileNameInRecentMenu, false)
    OES_PROPERTY(bool, HistoryOnlyWorkspaceNameInRecentMenu, true)

    OES_PROPERTY(bool, SyntaxGutter, true)
    OES_PROPERTY(bool, UnsupportedAsianChars, false)

    // Find/Replace dialog behaviour (md/editor_search_modeless_conversion_plan.md section 8): both default to
    // false, which is the modern modeless behaviour - the dialog survives losing the focus, and typing runs
    // live search previews. FindCloseOnDeactivate brings back the classic close-on-deactivate,
    // FindDisableLivePreview the pre-3.1 search-only-on-command dialog. Shown on the "Editor::General" page.
    OES_PROPERTY(bool, FindCloseOnDeactivate, false)
    OES_PROPERTY(bool, FindDisableLivePreview, false)

    // SQL formatter settings
    OES_PROPERTY(bool, FmtSimpleStmtEnabled, true)
    OES_PROPERTY(int, FmtSimpleStmtMaxLen, 60)
    OES_PROPERTY(bool, FmtSelectShortListEnabled, true)
    OES_PROPERTY(int, FmtSelectShortListMaxLen, 40)
    OES_PROPERTY(bool, FmtFromShortListEnabled, true)
    OES_PROPERTY(int, FmtFromShortListMaxLen, 40)
    OES_PROPERTY(bool, FmtAlignColumnAliases, true)
    OES_PROPERTY(int, FmtBlockShortMaxLen, 60)
    OES_PROPERTY(bool, FmtSelectStmtEnabled, true)
    OES_PROPERTY(int, FmtSelectStmtMaxLen, 60)
    OES_PROPERTY(bool, FmtGroupByShortListEnabled, true)
    OES_PROPERTY(int, FmtGroupByShortListMaxLen, 60)
    OES_PROPERTY(bool, FmtOrderByShortListEnabled, true)
    OES_PROPERTY(int, FmtOrderByShortListMaxLen, 60)
    OES_PROPERTY(bool, FmtSetOpBlankLine, false)
    OES_PROPERTY(int, FmtCaseWhenShortMaxLen, 40)
    OES_PROPERTY(int, FmtReturningMaxLen, 60)
    OES_PROPERTY(int, FmtReturningMaxItems, 5)
    OES_PROPERTY(int, FmtLogErrorsMaxLen, 40)
    OES_PROPERTY(bool, FmtAlignSetAssignments, true)
    OES_PROPERTY(bool, FmtAlignCaseInSet, true)
    OES_PROPERTY(bool, FmtBrickListEnabled, true)
    OES_PROPERTY(int, FmtBrickListMaxLineLen, 80)
    OES_PROPERTY(int, FmtBrickListMaxLineItems, 10)
    OES_PROPERTY(int, FmtBrickListMinItems, 5)
    OES_PROPERTY(bool, FmtBrickListLinkedInsert, true)
    OES_PROPERTY(bool, FmtBrickListLinkedSetOp, true)

    // PL/SQL formatter settings
    OES_PROPERTY(bool, FmtPlsqlDeclBlankLineSeparator, true)
    OES_PROPERTY(bool, FmtPlsqlBlankLineAroundFlowStmts, true)
    OES_PROPERTY(bool, FmtPlsqlBlankLineAroundSubprograms, true)
    OES_PROPERTY(bool, FmtPlsqlBlankLineAfterUnitHeader, true)
    OES_PROPERTY(bool, FmtPlsqlDmlBlankLineSeparator, true)
    OES_PROPERTY(bool, FmtPlsqlBlankLineBeforeComment, true)
    OES_PROPERTY(bool, FmtPlsqlIsOnNewLine, false)
    OES_PROPERTY(int, FmtPlsqlExpressionMaxLen, 80)
    OES_PROPERTY(int, FmtPlsqlParamListMaxLen, 80)
    OES_PROPERTY(bool, FmtPlsqlParamListAlignParen, false)
    OES_PROPERTY(int, FmtPlsqlConcatMaxLen, 80)
    OES_PROPERTY(bool, FmtPlsqlConcatKeepMixedPairTogether, true)
    OES_PROPERTY(bool, FmtPlsqlConcatBreakBetweenLiterals, true)
    OES_PROPERTY(bool, FmtPlsqlEndLineCommentKeepTrailing, true)
    OES_PROPERTY(int, FmtPlsqlEndLineCommentMaxCol, 120)

    // PL/SQL navigation and outline settings
    OES_PROPERTY(bool, PlSqlKeywordNavigation, true)
    OES_PROPERTY(int, PlSqlFileMaxTokens, 50000)
    OES_PROPERTY(int, PlSqlFileMaxLines, 3000)
    OES_PROPERTY(bool, PlSqlOutlineEnabled, true)
    OES_PROPERTY(bool, PlSqlOutlineSelectEnabled, true)
    OES_PROPERTY(bool, PlSqlOutlineSelectOnly, false) // enabled only select w/o from and where
    OES_PROPERTY(int, PlSqlOutlineMaxTopItems, 1000)
    OES_PROPERTY(bool, PlSqlOutlineFoldingEnabled, true) // in-editor code folding (md/CodeFolding.md)
    // The gutter tint of the region the caret sits in: paint only, never gates folding itself.
    OES_PROPERTY(bool, PlSqlOutlineFoldingHighlightCurrentRegion, true)
};

// The settings of a class of documents (a language and its file extensions).
class ClassSettings : public BaseSettings {
public:
    using AwareCollection = const std::vector<const SettingAware<ClassSettings>*>;
    using AwareCollectionIterator = AwareCollection::const_iterator;

    // Every streamed property, in the order of the attributes of the settings files.
    static AwareCollection& GetAwareCollection();

    OES_PROPERTY(std::string, Name, "Text")
    OES_PROPERTY(std::string, Extensions, "txt lst log")
    OES_PROPERTY(std::string, Language, "NONE")
    OES_PROPERTY(std::string, Delimiters, " \t\'\"\\()[]{}+-*/.,!?;:=><%|@&^")
    OES_PROPERTY(int, TabSpacing, 4)
    OES_PROPERTY(int, IndentSpacing, 4)
    OES_PROPERTY(int, IndentType, 0)
    OES_PROPERTY(bool, TabExpand, false)
    OES_PROPERTY(bool, NormalizeKeywords, false)
    OES_PROPERTY(EFileFormat, FileCreateAs, EFileFormat::Dos)
    OES_PROPERTY(std::string, FilenameTemplate, "Text&n")

    // Streamed by SettingsXmlStreamer as elements of their own, not as attributes.
    OES_OBJECT_PROPERTY(std::vector<int>, ColumnMarkersSet)
    OES_OBJECT_PROPERTY(VisualAttributesSet, VisualAttributesSet)

    // For the settings files and pages, which fill them in place.
    std::vector<int>& GetColumnMarkersSet() { return m_ColumnMarkersSet; }
    VisualAttributesSet& GetVisualAttributesSet() { return m_VisualAttributesSet; }
};

// The settings of a document: the global settings, the settings of its class, and the few properties of its
// class it overrides. It forwards to its subscribers the notifications of the global and class settings.
class Settings : public SettingsSubscriber, public BaseSettings {
    friend class SettingsCatalog;

public:
    // Takes the global settings and the default class of the catalog; throws std::out_of_range when the
    // catalog has no class.
    explicit Settings(const SettingsCatalog& settingsCatalog);
    Settings(const Settings&) = delete;
    // Takes the class and the overrides of `other`, and notifies the subscribers.
    Settings& operator=(const Settings& other);
    Settings(Settings&&) = delete;
    Settings& operator=(Settings&&) = delete;
    ~Settings() override;

    // class properties
    OES_CLASS_PROPERTY(std::string, Name)
    OES_CLASS_PROPERTY(std::string, Extensions)
    OES_CLASS_PROPERTY(std::string, Language)
    OES_CLASS_PROPERTY(std::string, Delimiters)
    OES_CLASS_PROPERTY(bool, NormalizeKeywords)
    OES_CLASS_PROPERTY(std::vector<int>, ColumnMarkersSet)
    OES_CLASS_PROPERTY(VisualAttributesSet, VisualAttributesSet)
    OES_CLASS_PROPERTY(std::string, FilenameTemplate)
    OES_CLASS_PROPERTY(EFileFormat, FileCreateAs)

    // overridden class properties
    OES_OVERRIDABLE_CLASS_PROPERTY(int, TabSpacing)
    OES_OVERRIDABLE_CLASS_PROPERTY(int, IndentSpacing)
    OES_OVERRIDABLE_CLASS_PROPERTY(int, IndentType)
    OES_OVERRIDABLE_CLASS_PROPERTY(bool, TabExpand)

    // global properties
    OES_GLOBAL_PROPERTY(bool, PrintBlackAndWhite)
    OES_GLOBAL_PROPERTY(bool, PrintLineNumbers)
    OES_GLOBAL_PROPERTY(std::string, PrintHeader)
    OES_GLOBAL_PROPERTY(std::string, PrintFooter)
    OES_GLOBAL_PROPERTY(int, PrintMarginMeasurement)
    OES_GLOBAL_PROPERTY(double, PrintLeftMargin)
    OES_GLOBAL_PROPERTY(double, PrintRightMargin)
    OES_GLOBAL_PROPERTY(double, PrintTopMargin)
    OES_GLOBAL_PROPERTY(double, PrintBottomMargin)

    OES_GLOBAL_PROPERTY(int, UndoLimit)
    OES_GLOBAL_PROPERTY(int, UndoMemLimit)
    OES_GLOBAL_PROPERTY(bool, UndoAfterSaving)
    OES_GLOBAL_PROPERTY(bool, TruncateSpaces)
    OES_GLOBAL_PROPERTY(bool, CursorBeyondEOL)
    OES_GLOBAL_PROPERTY(bool, CursorBeyondEOF)
    OES_GLOBAL_PROPERTY(bool, LineNumbers)
    OES_GLOBAL_PROPERTY(bool, VisibleSpaces)
    OES_GLOBAL_PROPERTY(bool, Ruler)
    OES_GLOBAL_PROPERTY(std::string, TimestampFormat)
    OES_GLOBAL_PROPERTY(bool, EOFMark)
    OES_GLOBAL_PROPERTY(bool, UseSmartHome)
    OES_GLOBAL_PROPERTY(bool, UseSmartEnd)
    OES_GLOBAL_PROPERTY(bool, ColumnMarkers)
    OES_GLOBAL_PROPERTY(bool, IndentGuide)

    OES_GLOBAL_PROPERTY(bool, BlockKeepMarking)
    OES_GLOBAL_PROPERTY(bool, BlockKeepMarkingAfterDragAndDrop)
    OES_GLOBAL_PROPERTY(bool, BlockDelAndBSDelete)
    OES_GLOBAL_PROPERTY(bool, BlockTypingOverwrite)
    OES_GLOBAL_PROPERTY(bool, BlockTabIndent)
    OES_GLOBAL_PROPERTY(bool, ColBlockDeleteSpaceAfterMove)
    OES_GLOBAL_PROPERTY(bool, ColBlockCursorToStartAfterPaste)
    OES_GLOBAL_PROPERTY(bool, ColBlockEditMode)
    OES_GLOBAL_PROPERTY(bool, ColInsertRevealLine)
    OES_GLOBAL_PROPERTY(std::string, MouseSelectionDelimiters)

    OES_GLOBAL_PROPERTY(bool, AutoCloseBrackets)
    OES_GLOBAL_PROPERTY(bool, AutoCloseBeforeWhitespaceOnly)
    OES_GLOBAL_PROPERTY(bool, AutoSurroundQuotes)
    OES_GLOBAL_PROPERTY(bool, AutoSurroundBrackets)
    OES_GLOBAL_PROPERTY(bool, AutoSurroundPlsqlQuoting)

    OES_GLOBAL_PROPERTY(EFileEncoding, Encoding)
    OES_GLOBAL_PROPERTY(bool, AsciiAsUtf8)

    OES_GLOBAL_PROPERTY(bool, FileLocking)
    OES_GLOBAL_PROPERTY(bool, FileMemMapForBig)
    OES_GLOBAL_PROPERTY(int, FileMemMapThreshold)
    OES_GLOBAL_PROPERTY(bool, FileSaveOnSwith)
    OES_GLOBAL_PROPERTY(bool, FileDetectChanges)
    OES_GLOBAL_PROPERTY(bool, FileReloadChanges)
    OES_GLOBAL_PROPERTY(bool, FileAutoscrollAfterReload)
    OES_GLOBAL_PROPERTY(bool, FileOverwriteReadonly)
    OES_GLOBAL_PROPERTY(EBackupMode, FileBackupV2)
    OES_GLOBAL_PROPERTY(std::string, FileBackupName)
    OES_GLOBAL_PROPERTY(std::string, FileBackupDirectoryV2)
    OES_GLOBAL_PROPERTY(int, FileBackupKeepDays)
    OES_GLOBAL_PROPERTY(int, FileBackupFolderMaxSize)
    OES_GLOBAL_PROPERTY(int, WorkspaceAutosaveInterval)
    OES_GLOBAL_PROPERTY(int, WorkspaceAutosaveFileLimit)

    OES_GLOBAL_PROPERTY(bool, AllowMultipleInstances)
    OES_GLOBAL_PROPERTY(bool, NewDocOnStartup)
    OES_GLOBAL_PROPERTY(bool, WorkDirFollowsDocument)
    OES_GLOBAL_PROPERTY(bool, SaveMainWinPosition)
    OES_GLOBAL_PROPERTY(std::string, Locale)
    OES_GLOBAL_PROPERTY(std::string, KeymapLayout)

    OES_GLOBAL_PROPERTY(bool, FileManagerShellContexMenuProperties)
    OES_GLOBAL_PROPERTY(bool, FileManagerShellContexMenuTortoiseGIT)
    OES_GLOBAL_PROPERTY(bool, FileManagerShellContexMenuTortoiseSVN)

    OES_GLOBAL_PROPERTY(bool, SyntaxGutter)
    OES_GLOBAL_PROPERTY(bool, UnsupportedAsianChars)

    // Find/Replace dialog behaviour (see GlobalSettings)
    OES_GLOBAL_PROPERTY(bool, FindCloseOnDeactivate)
    OES_GLOBAL_PROPERTY(bool, FindDisableLivePreview)

    // SQL formatter settings
    OES_GLOBAL_PROPERTY(bool, FmtSimpleStmtEnabled)
    OES_GLOBAL_PROPERTY(int, FmtSimpleStmtMaxLen)
    OES_GLOBAL_PROPERTY(bool, FmtSelectShortListEnabled)
    OES_GLOBAL_PROPERTY(int, FmtSelectShortListMaxLen)
    OES_GLOBAL_PROPERTY(bool, FmtFromShortListEnabled)
    OES_GLOBAL_PROPERTY(int, FmtFromShortListMaxLen)
    OES_GLOBAL_PROPERTY(bool, FmtAlignColumnAliases)
    OES_GLOBAL_PROPERTY(int, FmtBlockShortMaxLen)
    OES_GLOBAL_PROPERTY(bool, FmtSelectStmtEnabled)
    OES_GLOBAL_PROPERTY(int, FmtSelectStmtMaxLen)
    OES_GLOBAL_PROPERTY(bool, FmtGroupByShortListEnabled)
    OES_GLOBAL_PROPERTY(int, FmtGroupByShortListMaxLen)
    OES_GLOBAL_PROPERTY(bool, FmtOrderByShortListEnabled)
    OES_GLOBAL_PROPERTY(int, FmtOrderByShortListMaxLen)
    OES_GLOBAL_PROPERTY(bool, FmtSetOpBlankLine)
    OES_GLOBAL_PROPERTY(int, FmtCaseWhenShortMaxLen)
    OES_GLOBAL_PROPERTY(int, FmtReturningMaxLen)
    OES_GLOBAL_PROPERTY(int, FmtReturningMaxItems)
    OES_GLOBAL_PROPERTY(int, FmtLogErrorsMaxLen)
    OES_GLOBAL_PROPERTY(bool, FmtAlignSetAssignments)
    OES_GLOBAL_PROPERTY(bool, FmtAlignCaseInSet)
    OES_GLOBAL_PROPERTY(bool, FmtBrickListEnabled)
    OES_GLOBAL_PROPERTY(int, FmtBrickListMaxLineLen)
    OES_GLOBAL_PROPERTY(int, FmtBrickListMaxLineItems)
    OES_GLOBAL_PROPERTY(int, FmtBrickListMinItems)
    OES_GLOBAL_PROPERTY(bool, FmtBrickListLinkedInsert)
    OES_GLOBAL_PROPERTY(bool, FmtBrickListLinkedSetOp)

    // PL/SQL formatter settings
    OES_GLOBAL_PROPERTY(bool, FmtPlsqlDeclBlankLineSeparator)
    OES_GLOBAL_PROPERTY(bool, FmtPlsqlBlankLineAroundFlowStmts)
    OES_GLOBAL_PROPERTY(bool, FmtPlsqlBlankLineAroundSubprograms)
    OES_GLOBAL_PROPERTY(bool, FmtPlsqlBlankLineAfterUnitHeader)
    OES_GLOBAL_PROPERTY(bool, FmtPlsqlDmlBlankLineSeparator)
    OES_GLOBAL_PROPERTY(bool, FmtPlsqlBlankLineBeforeComment)
    OES_GLOBAL_PROPERTY(bool, FmtPlsqlIsOnNewLine)
    OES_GLOBAL_PROPERTY(int, FmtPlsqlExpressionMaxLen)
    OES_GLOBAL_PROPERTY(int, FmtPlsqlParamListMaxLen)
    OES_GLOBAL_PROPERTY(bool, FmtPlsqlParamListAlignParen)
    OES_GLOBAL_PROPERTY(int, FmtPlsqlConcatMaxLen)
    OES_GLOBAL_PROPERTY(bool, FmtPlsqlConcatKeepMixedPairTogether)
    OES_GLOBAL_PROPERTY(bool, FmtPlsqlConcatBreakBetweenLiterals)
    OES_GLOBAL_PROPERTY(bool, FmtPlsqlEndLineCommentKeepTrailing)
    OES_GLOBAL_PROPERTY(int, FmtPlsqlEndLineCommentMaxCol)

    // PL/SQL navigation and outline settings. The keyword navigation (between SELECT/FROM/WHERE and
    // IF/ELSE/END IF) is required by the outline, which the code folding requires.
    OES_GLOBAL_PROPERTY(bool, PlSqlKeywordNavigation)
    OES_GLOBAL_PROPERTY(int, PlSqlFileMaxTokens)
    OES_GLOBAL_PROPERTY(int, PlSqlFileMaxLines)
    OES_GLOBAL_PROPERTY(bool, PlSqlOutlineEnabled)
    OES_GLOBAL_PROPERTY(bool, PlSqlOutlineSelectEnabled)
    OES_GLOBAL_PROPERTY(bool, PlSqlOutlineSelectOnly)
    OES_GLOBAL_PROPERTY(int, PlSqlOutlineMaxTopItems)
    OES_GLOBAL_PROPERTY(bool, PlSqlOutlineFoldingEnabled)
    OES_GLOBAL_PROPERTY(bool, PlSqlOutlineFoldingHighlightCurrentRegion)

private:
    // Forwards the notifications of m_globalSettings and m_classSettings.
    void OnSettingsChanged() override { NotifySettingsChanged(); }

    void SetClassSetting(const ClassSettingsPtr& settings, bool notify);

    GlobalSettingsPtr m_globalSettings;
    ClassSettingsPtr m_classSettings;
};

// The global settings, the classes of documents and the templates of the languages.
//
// A document holds a pointer to a ClassSettings instance, so the classes are never removed. The settings
// dialogs edit a copy of the catalog and assign it back once validated: the assignment updates the classes in
// place, so that the documents see the changes.
class SettingsCatalog {
    friend class SettingsXmlStreamer;
    friend class TemplateXmlStreamer;

public:
    SettingsCatalog() = default;
    SettingsCatalog(const SettingsCatalog& other);
    // Copies into an empty catalog, or back into the catalog a copy was made from (same number of classes);
    // throws Platform::AppException otherwise. Notifies the subscribers of every class, not those of the
    // global settings: the documents are told through their class.
    SettingsCatalog& operator=(const SettingsCatalog& other);
    SettingsCatalog(SettingsCatalog&&) = delete;
    SettingsCatalog& operator=(SettingsCatalog&&) = delete;
    ~SettingsCatalog() = default;

    // Appends a class with the default settings; throws Platform::AppException when the name is taken.
    ClassSettings& CreateClass(const std::string& name);
    // Throws Platform::AppException when no class has this name.
    [[nodiscard]] ClassSettings& GetByName(const std::string& name) const;

    [[nodiscard]] GlobalSettingsPtr GetGlobalSettings() const { return m_globalSettings; }

    // The first class whose extensions list `ext`, whatever the case; without one, the default class, or
    // Platform::AppException when `useDefault` is false.
    [[nodiscard]] ClassSettingsPtr FindByExt(const std::string& ext, bool useDefault) const;
    // Throws Platform::AppException when no class has this name.
    [[nodiscard]] ClassSettingsPtr FindByName(const std::string& name) const;
    // The first class; throws std::out_of_range when there is none.
    [[nodiscard]] ClassSettingsPtr GetDefaults() const { return GetClassByPos(0); }

    [[nodiscard]] int GetClassCount() const { return static_cast<int>(m_classSettingsVector.size()); }
    // Throws std::out_of_range past the last class.
    [[nodiscard]] ClassSettingsPtr GetClassByPos(int i) const
    {
        return m_classSettingsVector.at(static_cast<std::size_t>(i));
    }

    // class/language template support
    [[nodiscard]] const TemplateCollection& GetTemplateCollection() const { return m_templateCollection; }
    // Null when the language has no template.
    [[nodiscard]] TemplatePtr GetTemplateByName(const std::string& name) const;
    TemplatePtr Add(const std::string& name) { return m_templateCollection.Add(name); }

    void InitializeSettings(Settings& settings) const;
    // Give `settings` the class of this name, or the class of this file extension, and notify its
    // subscribers.
    void SetClassSettingsByLang(const std::string& name, Settings& settings) const;
    void SetClassSettingsByExt(const std::string& ext, Settings& settings) const;

private:
    [[nodiscard]] ClassSettingsPtr FindClass(const std::string& name) const;

    GlobalSettingsPtr m_globalSettings{std::make_shared<GlobalSettings>()};
    ClassSettingsVector m_classSettingsVector;
    TemplateCollection m_templateCollection;
};

} // namespace OpenEditor
