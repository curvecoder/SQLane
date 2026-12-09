/* 
    SQLTools is a tool for Oracle database developers and DBAs.
    Copyright (C) 1997-2004 Aleksey Kochetov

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

#include "stdafx.h"
#include "App/SQLTools.h"
#include "Platform/AppGlobal.h"
#include "Text/ResourceText.h"
#include "Platform/GUICommandDictionary.h"
#include <Platform/ConfigFilesLocator.h>
#include "OpenEditor/OEDocument.h"
#include "App/MainFrm.h"
#include "App/FlatVisualStyle.h"
#include "App/CommandLineParser.h"
#include <sstream>
#include "App/ConnectionTasks.h"

/*
    30.03.2003 improvement, command line support, try sqltools /h to get help
    24.09.2007 some improvements taken from sqltools++ by Randolf Geist
*/

#ifdef _DEBUG
#define new DEBUG_NEW
#undef THIS_FILE
static char THIS_FILE[] = __FILE__;
#endif

using namespace Controls;

    const int SQLTOOLS_COPYDATA_ID = 2;

 /*
 TODO Map the following commands

ID_GRID_COPY_AS_TEXT            
ID_GRID_COPY_AS_PLSQL_VALUES    
ID_GRID_COPY_AS_PLSQL_EXPRESSION
ID_GRID_COPY_AS_PLSQL_IN_LIST   
ID_GRID_COPY_AS_PLSQL_INSERTS   
ID_GRID_COPY_AS_MARKDOWN        

ID_GRID_POPUP                   
ID_GRIDPOPUP_TEXT               
ID_GRIDPOPUP_HTML               
ID_GRIDPOPUP_WORDWRAP           
ID_GRIDPOPUP_CLOSE              
*/

void CSQLToolsApp::InitGUICommand ()
{
#if (ID_APP_DBLKEYACCEL_FIRST != 0xDF00 || ID_APP_DBLKEYACCEL_LAST != 0xDFFF)
#pragma error("Check ID_APP_DBLKEYACCEL_FIRST or ID_APP_DBLKEYACCEL_LAST definition")
#endif

    if (!Platform::GUICommandDictionary::m_firstDblKeyAccelCommandId)
    {
    Platform::GUICommandDictionary::m_firstDblKeyAccelCommandId = ID_APP_DBLKEYACCEL_FIRST;

//File
    Platform::GUICommandDictionary::InsertCommand("File.New",                        ID_FILE_NEW);
    Platform::GUICommandDictionary::InsertCommand("File.NewExtended",                ID_FILE_NEW_EXT);
    Platform::GUICommandDictionary::InsertCommand("File.Open",                       ID_FILE_OPEN);
    Platform::GUICommandDictionary::InsertCommand("File.Reload",                     ID_FILE_RELOAD);
    Platform::GUICommandDictionary::InsertCommand("File.Close",                      ID_FILE_CLOSE);
    Platform::GUICommandDictionary::InsertCommand("File.CloseAll",                   ID_FILE_CLOSE_ALL);
    Platform::GUICommandDictionary::InsertCommand("File.Save",                       ID_FILE_SAVE);
    Platform::GUICommandDictionary::InsertCommand("File.SaveAs",                     ID_FILE_SAVE_AS);
    Platform::GUICommandDictionary::InsertCommand("File.SaveAll",                    ID_FILE_SAVE_ALL);
    Platform::GUICommandDictionary::InsertCommand("File.ShowFileLocation",           ID_FILE_SYNC_LOCATION);
    Platform::GUICommandDictionary::InsertCommand("File.CopyFileLocation",           ID_FILE_COPY_LOCATION);
    Platform::GUICommandDictionary::InsertCommand("File.PageSetup",                  ID_EDIT_PRINT_PAGE_SETUP);
    Platform::GUICommandDictionary::InsertCommand("File.PrintSetup",                 ID_FILE_PRINT_SETUP);
    Platform::GUICommandDictionary::InsertCommand("File.PrintPreview",               ID_FILE_PRINT_PREVIEW);
    Platform::GUICommandDictionary::InsertCommand("File.Print",                      ID_FILE_PRINT);
    Platform::GUICommandDictionary::InsertCommand("File.Exit",                       ID_APP_EXIT);
//Edit
    Platform::GUICommandDictionary::InsertCommand("Edit.Undo",                       ID_EDIT_UNDO);
    Platform::GUICommandDictionary::InsertCommand("Edit.Undo",                       ID_EDIT_UNDO);
    Platform::GUICommandDictionary::InsertCommand("Edit.Redo",                       ID_EDIT_REDO);
    Platform::GUICommandDictionary::InsertCommand("Edit.Cut",                        ID_EDIT_CUT);
    Platform::GUICommandDictionary::InsertCommand("Edit.Cut",                        ID_EDIT_CUT);
    Platform::GUICommandDictionary::InsertCommand("Edit.Copy",                       ID_EDIT_COPY);
    Platform::GUICommandDictionary::InsertCommand("Edit.Copy",                       ID_EDIT_COPY);
    Platform::GUICommandDictionary::InsertCommand("Edit.Paste",                      ID_EDIT_PASTE);
    Platform::GUICommandDictionary::InsertCommand("Edit.Paste",                      ID_EDIT_PASTE);
    Platform::GUICommandDictionary::InsertCommand("Edit.CutAppend",                  ID_EDIT_CUT_N_APPEND);
    Platform::GUICommandDictionary::InsertCommand("Edit.CutAppend",                  ID_EDIT_CUT_N_APPEND);
    Platform::GUICommandDictionary::InsertCommand("Edit.CutBookmarkedLines",         ID_EDIT_CUT_BOOKMARKED);
    Platform::GUICommandDictionary::InsertCommand("Edit.CopyAppend",                 ID_EDIT_COPY_N_APPEND);
    Platform::GUICommandDictionary::InsertCommand("Edit.CopyAppend",                 ID_EDIT_COPY_N_APPEND);
    Platform::GUICommandDictionary::InsertCommand("Edit.CopyBookmarkedLines",        ID_EDIT_COPY_BOOKMARKED);
    Platform::GUICommandDictionary::InsertCommand("Edit.Delete",                     ID_EDIT_DELETE);
    Platform::GUICommandDictionary::InsertCommand("Edit.DeletetoEndOfWord",          ID_EDIT_DELETE_WORD_TO_RIGHT);
    Platform::GUICommandDictionary::InsertCommand("Edit.DeleteWordBack",             ID_EDIT_DELETE_WORD_TO_LEFT);
    Platform::GUICommandDictionary::InsertCommand("Edit.DeleteLine",                 ID_EDIT_DELETE_LINE);
    Platform::GUICommandDictionary::InsertCommand("Edit.DeleteBookmarkedLines",      ID_EDIT_DELETE_BOOKMARKED);
    Platform::GUICommandDictionary::InsertCommand("Edit.SelectWord",                 ID_EDIT_SELECT_WORD);
    Platform::GUICommandDictionary::InsertCommand("Edit.SelectLine",                 ID_EDIT_SELECT_LINE);
    Platform::GUICommandDictionary::InsertCommand("Edit.SelectAll",                  ID_EDIT_SELECT_ALL);
    Platform::GUICommandDictionary::InsertCommand("Edit.ScrollUp",                   ID_EDIT_SCROLL_UP);
    Platform::GUICommandDictionary::InsertCommand("Edit.ScrollToCenter",             ID_EDIT_SCROLL_CENTER);
    Platform::GUICommandDictionary::InsertCommand("Edit.ScrollToCenter",             ID_EDIT_SCROLL_CENTER);
    Platform::GUICommandDictionary::InsertCommand("Edit.ScrollDown",                 ID_EDIT_SCROLL_DOWN);
    Platform::GUICommandDictionary::InsertCommand("Edit.DupLineOrSelection",         ID_EDIT_DUP_LINE_OR_SELECTION);
//Search
    Platform::GUICommandDictionary::InsertCommand("Edit.Find",                       ID_EDIT_FIND);
    Platform::GUICommandDictionary::InsertCommand("Edit.Replace",                    ID_EDIT_REPLACE);
    Platform::GUICommandDictionary::InsertCommand("Edit.FindNext",                   ID_EDIT_FIND_NEXT);
    Platform::GUICommandDictionary::InsertCommand("Edit.FindPrevious",               ID_EDIT_FIND_PREVIOUS);
    Platform::GUICommandDictionary::InsertCommand("Edit.FindSelectedNext",           ID_EDIT_FIND_SELECTED_NEXT    );
    Platform::GUICommandDictionary::InsertCommand("Edit.FindSelectedPrevious",       ID_EDIT_FIND_SELECTED_PREVIOUS);
    Platform::GUICommandDictionary::InsertCommand("Edit.GoTo",                       ID_EDIT_GOTO);
    Platform::GUICommandDictionary::InsertCommand("Edit.JumpNext",                   ID_EDIT_NEXT);
    Platform::GUICommandDictionary::InsertCommand("Edit.JumpPrevious",               ID_EDIT_PREVIOUS);
    Platform::GUICommandDictionary::InsertCommand("Edit.ToggleBookmark",             ID_EDIT_BKM_TOGGLE);
    Platform::GUICommandDictionary::InsertCommand("Edit.NextBookmark",               ID_EDIT_BKM_NEXT);
    Platform::GUICommandDictionary::InsertCommand("Edit.PreviousBookmark",           ID_EDIT_BKM_PREV);
    Platform::GUICommandDictionary::InsertCommand("Edit.RemoveallBookmarks",         ID_EDIT_BKM_REMOVE_ALL);
//SetRandomBookmark
    Platform::GUICommandDictionary::InsertCommand("Edit.SetRandomBookmark.0",        ID_EDIT_BKM_SET_0);
    Platform::GUICommandDictionary::InsertCommand("Edit.SetRandomBookmark.1",        ID_EDIT_BKM_SET_1);
    Platform::GUICommandDictionary::InsertCommand("Edit.SetRandomBookmark.2",        ID_EDIT_BKM_SET_2);
    Platform::GUICommandDictionary::InsertCommand("Edit.SetRandomBookmark.3",        ID_EDIT_BKM_SET_3);
    Platform::GUICommandDictionary::InsertCommand("Edit.SetRandomBookmark.4",        ID_EDIT_BKM_SET_4);
    Platform::GUICommandDictionary::InsertCommand("Edit.SetRandomBookmark.5",        ID_EDIT_BKM_SET_5);
    Platform::GUICommandDictionary::InsertCommand("Edit.SetRandomBookmark.6",        ID_EDIT_BKM_SET_6);
    Platform::GUICommandDictionary::InsertCommand("Edit.SetRandomBookmark.7",        ID_EDIT_BKM_SET_7);
    Platform::GUICommandDictionary::InsertCommand("Edit.SetRandomBookmark.8",        ID_EDIT_BKM_SET_8);
    Platform::GUICommandDictionary::InsertCommand("Edit.SetRandomBookmark.9",        ID_EDIT_BKM_SET_9);
//GetRandomBookmark
    Platform::GUICommandDictionary::InsertCommand("Edit.GetRandomBookmark.0",        ID_EDIT_BKM_GET_0);
    Platform::GUICommandDictionary::InsertCommand("Edit.GetRandomBookmark.1",        ID_EDIT_BKM_GET_1);
    Platform::GUICommandDictionary::InsertCommand("Edit.GetRandomBookmark.2",        ID_EDIT_BKM_GET_2);
    Platform::GUICommandDictionary::InsertCommand("Edit.GetRandomBookmark.3",        ID_EDIT_BKM_GET_3);
    Platform::GUICommandDictionary::InsertCommand("Edit.GetRandomBookmark.4",        ID_EDIT_BKM_GET_4);
    Platform::GUICommandDictionary::InsertCommand("Edit.GetRandomBookmark.5",        ID_EDIT_BKM_GET_5);
    Platform::GUICommandDictionary::InsertCommand("Edit.GetRandomBookmark.6",        ID_EDIT_BKM_GET_6);
    Platform::GUICommandDictionary::InsertCommand("Edit.GetRandomBookmark.7",        ID_EDIT_BKM_GET_7);
    Platform::GUICommandDictionary::InsertCommand("Edit.GetRandomBookmark.8",        ID_EDIT_BKM_GET_8);
    Platform::GUICommandDictionary::InsertCommand("Edit.GetRandomBookmark.9",        ID_EDIT_BKM_GET_9);
    Platform::GUICommandDictionary::InsertCommand("Edit.FindMatch",                  ID_EDIT_FIND_MATCH);
    Platform::GUICommandDictionary::InsertCommand("Edit.FindMatchSelect",            ID_EDIT_FIND_MATCH_N_SELECT);
    Platform::GUICommandDictionary::InsertCommand("Edit.FindInFile",                 ID_FILE_FIND_IN_FILE);
//Format
    Platform::GUICommandDictionary::InsertCommand("Edit.Sort",                       ID_EDIT_SORT);
    Platform::GUICommandDictionary::InsertCommand("Edit.IndentSelection",            ID_EDIT_INDENT);
    Platform::GUICommandDictionary::InsertCommand("Edit.UndentSelection",            ID_EDIT_UNDENT);
    Platform::GUICommandDictionary::InsertCommand("Edit.UntabifySelection",          ID_EDIT_UNTABIFY);
    Platform::GUICommandDictionary::InsertCommand("Edit.TabifySelectionAll",         ID_EDIT_TABIFY);
    Platform::GUICommandDictionary::InsertCommand("Edit.TabifySelectionLeading",     ID_EDIT_TABIFY_LEADING);
    Platform::GUICommandDictionary::InsertCommand("Edit.NormalizeKeyword",           ID_EDIT_NORMALIZE_TEXT);
    Platform::GUICommandDictionary::InsertCommand("Edit.Lowercase",                  ID_EDIT_LOWER);
    Platform::GUICommandDictionary::InsertCommand("Edit.Uppercase",                  ID_EDIT_UPPER);
    Platform::GUICommandDictionary::InsertCommand("Edit.Capitalize",                 ID_EDIT_CAPITALIZE);
    Platform::GUICommandDictionary::InsertCommand("Edit.InvertCase",                 ID_EDIT_INVERT_CASE);
    Platform::GUICommandDictionary::InsertCommand("Edit.CommentLine",                ID_EDIT_COMMENT);
    Platform::GUICommandDictionary::InsertCommand("Edit.UncommentLine",              ID_EDIT_UNCOMMENT);
    Platform::GUICommandDictionary::InsertCommand("Edit.ExpandTemplate",             ID_EDIT_EXPAND_TEMPLATE);
    Platform::GUICommandDictionary::InsertCommand("Edit.CreateTemplate",             ID_EDIT_CREATE_TEMPLATE);
    Platform::GUICommandDictionary::InsertCommand("Edit.Autocomplete",               ID_EDIT_AUTOCOMPLETE);
    Platform::GUICommandDictionary::InsertCommand("Edit.DatetimeStamp",              ID_EDIT_DATETIME_STAMP);
    Platform::GUICommandDictionary::InsertCommand("Edit.OpenFileUnderCursor",        ID_EDIT_OPENFILEUNDERCURSOR);
    Platform::GUICommandDictionary::InsertCommand("Edit.FormatSQL",                  ID_EDIT_FORMAT_SQL);
    Platform::GUICommandDictionary::InsertCommand("Edit.FormatSQLwithSettings",      ID_EDIT_FORMAT_SQL_WITH_SETTINGS);
//Outlining (md/CodeFolding.md stage 7). Ctrl+M is the chord prefix; second keys
//are plain (Ctrl+M,S), matching how the dictionary parses multi-key accelerators.
    Platform::GUICommandDictionary::InsertCommand("Edit.CollapseCurrentRegion",      ID_EDIT_FOLD_COLLAPSE_CURRENT);
    Platform::GUICommandDictionary::InsertCommand("Edit.ExpandCurrentRegion",        ID_EDIT_FOLD_EXPAND_CURRENT);
    Platform::GUICommandDictionary::InsertCommand("Edit.ToggleCurrentRegion",        ID_EDIT_FOLD_TOGGLE_CURRENT);
    Platform::GUICommandDictionary::InsertCommand("Edit.ExpandCurrentSubtree",       ID_EDIT_FOLD_EXPAND_SUBTREE);
    Platform::GUICommandDictionary::InsertCommand("Edit.CollapseAllFolds",           ID_EDIT_FOLD_COLLAPSE_ALL);
    Platform::GUICommandDictionary::InsertCommand("Edit.ExpandAllFolds",             ID_EDIT_FOLD_EXPAND_ALL);
    Platform::GUICommandDictionary::InsertCommand("Edit.ToggleAllFolds",             ID_EDIT_FOLD_TOGGLE_ALL);
    Platform::GUICommandDictionary::InsertCommand("Edit.CollapseToLevel1",           ID_EDIT_FOLD_COLLAPSE_LEVEL1);
    Platform::GUICommandDictionary::InsertCommand("Edit.CollapseToLevel2",           ID_EDIT_FOLD_COLLAPSE_LEVEL2);
    Platform::GUICommandDictionary::InsertCommand("Edit.CollapseToLevel3",           ID_EDIT_FOLD_COLLAPSE_LEVEL3);
    Platform::GUICommandDictionary::InsertCommand("Edit.ToggleFoldingEnabled",       ID_EDIT_FOLD_TOGGLE_ENABLED);
//Text/Format
    Platform::GUICommandDictionary::InsertCommand("Edit.JoinLines",                  ID_EDIT_FORMAT_JOIN_LINES);
    Platform::GUICommandDictionary::InsertCommand("Edit.SplitLine",                  ID_EDIT_FORMAT_SPLIT_LINES);
    Platform::GUICommandDictionary::InsertCommand("Edit.RemoveBlankLines",           ID_EDIT_FORMAT_REMOVE_BLANK);
    Platform::GUICommandDictionary::InsertCommand("Edit.RemoveExcessiveBlankLines",  ID_EDIT_FORMAT_REMOVE_EXCESSIVE_BLANK);
    Platform::GUICommandDictionary::InsertCommand("Edit.TrimLeadingSpaces",          ID_EDIT_FORMAT_TRIM_LEADING_SPACES);
    Platform::GUICommandDictionary::InsertCommand("Edit.TrimExcessiveSpaces",        ID_EDIT_FORMAT_TRIM_EXCESSIVE_SPACES);
    Platform::GUICommandDictionary::InsertCommand("Edit.TrimTrailingSpaces",         ID_EDIT_FORMAT_TRIM_TRAILING_SPACES);

    Platform::GUICommandDictionary::InsertCommand("Edit.ColumnInsert",               ID_EDIT_COLUMN_INSERT_FILL);     
    Platform::GUICommandDictionary::InsertCommand("Edit.ColumnInsertNumber",         ID_EDIT_COLUMN_INSERT_NUMBER);   
    Platform::GUICommandDictionary::InsertCommand("Edit.ColumnLeftJustify",          ID_EDIT_COLUMN_LEFT_JUSTIFY);    
    Platform::GUICommandDictionary::InsertCommand("Edit.ColumnCenterJustify",        ID_EDIT_COLUMN_CENTER_JUSTIFY);  
    Platform::GUICommandDictionary::InsertCommand("Edit.ColumnRightJustify",         ID_EDIT_COLUMN_RIGT_JUSTIFY);    

    Platform::GUICommandDictionary::InsertCommand("Edit.FileFormat_Winows",          ID_EDIT_FILE_FORMAT_WINOWS);
    Platform::GUICommandDictionary::InsertCommand("Edit.FileFormat_Unix"  ,          ID_EDIT_FILE_FORMAT_UNIX  );
    Platform::GUICommandDictionary::InsertCommand("Edit.FileFormat_Mac"   ,          ID_EDIT_FILE_FORMAT_MAC   );
//Text
    Platform::GUICommandDictionary::InsertCommand("Edit.StreamSelection",            ID_EDIT_STREAM_SEL);
    Platform::GUICommandDictionary::InsertCommand("Edit.ColumnSelection",            ID_EDIT_COLUMN_SEL);
    Platform::GUICommandDictionary::InsertCommand("Edit.ToggleSelectionMode",        ID_EDIT_TOGGLES_SEL);
    Platform::GUICommandDictionary::InsertCommand("Edit.VisibleSpaces",              ID_EDIT_VIEW_WHITE_SPACE);
    Platform::GUICommandDictionary::InsertCommand("Edit.LineNumbers",                ID_EDIT_VIEW_LINE_NUMBERS);
    Platform::GUICommandDictionary::InsertCommand("Edit.SyntaxGutter",               ID_EDIT_VIEW_SYNTAX_GUTTER);
    Platform::GUICommandDictionary::InsertCommand("Edit.Ruler",                      ID_EDIT_VIEW_RULER);
    Platform::GUICommandDictionary::InsertCommand("Edit.FileSettings",               ID_EDIT_FILE_SETTINGS);
    Platform::GUICommandDictionary::InsertCommand("Edit.PermanentSettings",          ID_APP_SETTINGS); //ID_EDIT_PERMANENT_SETTINGS
    Platform::GUICommandDictionary::InsertCommand("Edit.ColumnMarkers",              ID_EDIT_VIEW_COLUMN_MARKERS);
    Platform::GUICommandDictionary::InsertCommand("Edit.IndentGuide",                ID_EDIT_VIEW_INDENT_GUIDE);
//View
    Platform::GUICommandDictionary::InsertCommand("View.Toolbar",                    ID_VIEW_TOOLBAR);
    Platform::GUICommandDictionary::InsertCommand("View.StatusBar",                  ID_VIEW_STATUS_BAR);
    Platform::GUICommandDictionary::InsertCommand("View.FilePanel",                  ID_VIEW_FILE_PANEL);
    Platform::GUICommandDictionary::InsertCommand("View.History",                    ID_VIEW_HISTORY); // FRM
    Platform::GUICommandDictionary::InsertCommand("View.Snippets",                   ID_VIEW_SNIPPETS);
    Platform::GUICommandDictionary::InsertCommand("View.NextPane",                   ID_CUSTOM_NEXT_PANE); // there is a big difference
    Platform::GUICommandDictionary::InsertCommand("View.PrevPane",                   ID_CUSTOM_PREV_PANE); // between ID_NEXT_PANE and ID_CUSTOM_NEXT_PANE
//Window
    Platform::GUICommandDictionary::InsertCommand("Window.NewWindow",                ID_WINDOW_NEW);
    Platform::GUICommandDictionary::InsertCommand("Window.Cascade",                  ID_WINDOW_CASCADE);
    Platform::GUICommandDictionary::InsertCommand("Window.TileHorizontally",         ID_WINDOW_TILE_HORZ);
    Platform::GUICommandDictionary::InsertCommand("Window.TileVertically",           ID_WINDOW_TILE_VERT);
    Platform::GUICommandDictionary::InsertCommand("Window.ArrangeIcons",             ID_WINDOW_ARRANGE);
    Platform::GUICommandDictionary::InsertCommand("Window.LastWindow",               ID_WINDOW_LAST);
//Help
    Platform::GUICommandDictionary::InsertCommand("Help.AboutOpenEditor",            ID_APP_ABOUT);
//Workspace
    Platform::GUICommandDictionary::InsertCommand("Workspace.Copy",                  ID_WORKSPACE_COPY);
    Platform::GUICommandDictionary::InsertCommand("Workspace.Paste",                 ID_WORKSPACE_PASTE);
    Platform::GUICommandDictionary::InsertCommand("Workspace.Save",                  ID_WORKSPACE_SAVE); 
    Platform::GUICommandDictionary::InsertCommand("Workspace.SaveAs",                ID_WORKSPACE_SAVE_AS);
    Platform::GUICommandDictionary::InsertCommand("Workspace.SaveQuick",             ID_WORKSPACE_SAVE_QUICK); 
    Platform::GUICommandDictionary::InsertCommand("Workspace.Open",                  ID_WORKSPACE_OPEN);
    Platform::GUICommandDictionary::InsertCommand("Workspace.OpenQuick",             ID_WORKSPACE_OPEN_QUICK); 
    Platform::GUICommandDictionary::InsertCommand("Workspace.OpenAutosaved",         ID_WORKSPACE_OPEN_AUTOSAVED);
    Platform::GUICommandDictionary::InsertCommand("Workspace.OpenClose",             ID_WORKSPACE_CLOSE);         


//SQLTools command set
//View
    Platform::GUICommandDictionary::InsertCommand("View.OpenFiles",                  ID_VIEW_OPEN_FILES);
    Platform::GUICommandDictionary::InsertCommand("View.ObjectTree",                 ID_SQL_OBJ_VIEWER);
    Platform::GUICommandDictionary::InsertCommand("View.ObjectTreeSetFocus",         ID_SQL_OBJ_VIEWER_SETFOCUS);
    Platform::GUICommandDictionary::InsertCommand("View.Properties",                 ID_VIEW_PROPERTIES);
    Platform::GUICommandDictionary::InsertCommand("View.ObjectList",                 ID_SQL_DB_SOURCE);
    Platform::GUICommandDictionary::InsertCommand("View.CodeOutline",                ID_VIEW_CODE_OUTLINE);
    Platform::GUICommandDictionary::InsertCommand("View.FindInFiles",                ID_FILE_SHOW_GREP_OUTPUT);
//Session
    Platform::GUICommandDictionary::InsertCommand("Session.Connect",                 ID_SQL_CONNECT);
    Platform::GUICommandDictionary::InsertCommand("Session.Disconnect",              ID_SQL_DISCONNECT);
    Platform::GUICommandDictionary::InsertCommand("Session.Reconnect",               ID_SQL_RECONNECT);
    Platform::GUICommandDictionary::InsertCommand("Session.Cancel",                  ID_SQL_CANCEL);
    Platform::GUICommandDictionary::InsertCommand("Session.Commit",                  ID_SQL_COMMIT);
    Platform::GUICommandDictionary::InsertCommand("Session.Rollback",                ID_SQL_ROLLBACK);
    Platform::GUICommandDictionary::InsertCommand("Session.EnableDbmsOutput",        ID_SQL_DBMS_OUTPUT);
    Platform::GUICommandDictionary::InsertCommand("Session.EnableSessionStatistics", ID_SQL_SESSION_STATISTICS);
    Platform::GUICommandDictionary::InsertCommand("Session.RefreshObjectCache",      ID_SQL_REFRESH_OBJECT_CACHE);
    Platform::GUICommandDictionary::InsertCommand("Session.ToggleReadOnly",          ID_SQL_READ_ONLY);
//Script
    Platform::GUICommandDictionary::InsertCommand("Script.Execute",                  ID_SQL_EXECUTE);
    Platform::GUICommandDictionary::InsertCommand("Script.ExecuteFromCursor",        ID_SQL_EXECUTE_FROM_CURSOR);
    Platform::GUICommandDictionary::InsertCommand("Script.HaltOnError",              ID_SQL_HALT_ON_ERROR);
    Platform::GUICommandDictionary::InsertCommand("Script.ExecuteCurrent",           ID_SQL_EXECUTE_CURRENT);
    Platform::GUICommandDictionary::InsertCommand("Script.ExecuteCurrentAlt",        ID_SQL_EXECUTE_CURRENT_ALT);
    Platform::GUICommandDictionary::InsertCommand("Script.ExecuteCurrentAndStep",    ID_SQL_EXECUTE_CURRENT_AND_STEP);
    Platform::GUICommandDictionary::InsertCommand("Script.ExecuteInSQLPlus",         ID_SQL_EXECUTE_IN_SQLPLUS);
    Platform::GUICommandDictionary::InsertCommand("Script.NextError",                ID_SQL_NEXT_ERROR);
    Platform::GUICommandDictionary::InsertCommand("Script.PreviousError",            ID_SQL_PREV_ERROR);
    Platform::GUICommandDictionary::InsertCommand("Script.GetHistoryAndStepBack",    ID_SQL_HISTORY_GET_AND_STEPBACK);
    Platform::GUICommandDictionary::InsertCommand("Script.StepForwardAndGetHistory", ID_SQL_HISTORY_STEPFORWARD_AND_GET);
    Platform::GUICommandDictionary::InsertCommand("Script.FindObject",               ID_SQL_DESCRIBE);
    Platform::GUICommandDictionary::InsertCommand("Script.QuickQuery",               ID_SQL_QUICK_QUERY);
    Platform::GUICommandDictionary::InsertCommand("Script.QuickCount",               ID_SQL_QUICK_COUNT);
    Platform::GUICommandDictionary::InsertCommand("Script.LoadDDL",                  ID_SQL_LOAD);
    Platform::GUICommandDictionary::InsertCommand("Script.LoadDDLWithDbmsMetadata",  ID_SQL_LOAD_WITH_DBMS_METADATA);
    Platform::GUICommandDictionary::InsertCommand("Script.ExplainPlan",              ID_SQL_EXPLAIN_PLAN);
    Platform::GUICommandDictionary::InsertCommand("Script.SubstitutionVariables",    ID_SQL_SUBSTITUTION_VARIABLES);
//Grid
    Platform::GUICommandDictionary::InsertCommand("Grid.ShowPopupViewer",            ID_GRID_POPUP);
//Tools
    Platform::GUICommandDictionary::InsertCommand("Tools.ExtractSchemaDDL",          ID_SQL_EXTRACT_SCHEMA);
    Platform::GUICommandDictionary::InsertCommand("Tools.TableTransformationHelper", ID_SQL_TABLE_TRANSFORMER);
    Platform::GUICommandDictionary::InsertCommand("Tools.SessionDdlGridSettings",    ID_APP_SETTINGS);
//Window
    Platform::GUICommandDictionary::InsertCommand("Window.NextPane",                 ID_CUSTOM_NEXT_PANE);
    Platform::GUICommandDictionary::InsertCommand("Window.PreviousPane",             ID_CUSTOM_PREV_PANE);
    Platform::GUICommandDictionary::InsertCommand("Window.NextTab",                  ID_CUSTOM_NEXT_TAB);
    Platform::GUICommandDictionary::InsertCommand("Window.PreviousTab",              ID_CUSTOM_PREV_TAB);
    Platform::GUICommandDictionary::InsertCommand("Window.ActivateSplitter",         ID_WINDOW_SPLIT);
    Platform::GUICommandDictionary::InsertCommand("Window.SplitterDown",             ID_CUSTOM_SPLITTER_DOWN);
    Platform::GUICommandDictionary::InsertCommand("Window.SplitterUp",               ID_CUSTOM_SPLITTER_UP);
    Platform::GUICommandDictionary::InsertCommand("Window.PrevWindow",               ID_WINDOW_PREV);
    Platform::GUICommandDictionary::InsertCommand("Window.NextWindow",               ID_WINDOW_NEXT);
//Help
    Platform::GUICommandDictionary::InsertCommand("Help.Help",                       ID_HELP);
    Platform::GUICommandDictionary::InsertCommand("Help.SqlHelp",                    ID_SQL_HELP);
    Platform::GUICommandDictionary::InsertCommand("Help.ContextHelp",                ID_CONTEXT_HELP);

    Platform::GUICommandDictionary::InsertCommand("Test",                            ID_TEST);
    }

    // only a keymap "custom" is loading from a file and can be changed by a user, 
    // all others are loaded from the application resources 
    // so we don't need to upgrade those keymaps anymore
    // what is more complicated in the case of multi-user configuration (multiple private config folders)

    std::wstring path;
    std::unique_ptr<std::istream> is;
    string keymap = COEDocument::GetSettingsCatalog().GetGlobalSettings()->GetKeymapLayout();
    bool custom = !stricmp(keymap.c_str(), "custom");
    keymap += ".keymap";

    if (custom && Platform::ConfigFilesLocator::GetFilePath(Text::wstr(keymap).c_str(), path))
        is.reset(new std::ifstream(path.c_str()));
    else
    {
        string text;
        
        if (Text::AppLoadTextFromResources(Text::wstr(keymap).c_str(), L"TEXT", text))
        {
            is.reset(new std::istringstream(text));
            if (custom) 
                std::ofstream(path.c_str(), std::ios_base::out|std::ios_base::binary) << text;
        }
        else
            THROW_APP_EXCEPTION("Cannot load \"" +  keymap + "\" from the application resources.");
    }

    Platform::GUICommandDictionary::BuildAcceleratorTable(*is.get(), m_accelTable);
}

void CSQLToolsApp::UpdateAccelAndMenu ()
{
    {
        POSITION pos = m_pDocManager->GetFirstDocTemplatePosition();
        while (pos != NULL)
        {
            CDocTemplate* pTemplate = m_pDocManager->GetNextDocTemplate(pos);
            if (pTemplate && pTemplate->IsKindOf(RUNTIME_CLASS(CMultiDocTemplate)))
            {
                ((CMultiDocTemplate*)pTemplate)->m_hAccelTable = m_accelTable;
                Platform::GUICommandDictionary::AddAccelDescriptionToMenu(((CMultiDocTemplate*)pTemplate)->m_hMenuShared);
                FlatVisualStyle::MatchMenuBarColor(((CMultiDocTemplate*)pTemplate)->m_hMenuShared);
            }
        }

        if (m_pMainWnd->IsKindOf(RUNTIME_CLASS(CFrameWnd)))
        {
            ((CFrameWnd*)m_pMainWnd)->m_hAccelTable = m_accelTable;
            Platform::GUICommandDictionary::AddAccelDescriptionToMenu(((CFrameWnd*)m_pMainWnd)->m_hMenuDefault);
            FlatVisualStyle::MatchMenuBarColor(((CFrameWnd*)m_pMainWnd)->m_hMenuDefault);
            m_pMainWnd->DrawMenuBar();
        }

    }
    
    if (m_pMainWnd->IsKindOf(RUNTIME_CLASS(CMDIMainFrame)))
        ((CMDIMainFrame*)m_pMainWnd)->UpdateViewerAccelerationKeyLabels();

    // FRM
    if (m_pMainWnd->IsKindOf(RUNTIME_CLASS(CMDIMainFrame)))
        ((CMDIMainFrame*)m_pMainWnd)->UpdateViewerAccelerationKeyLabels();
}

    void CALLBACK EXPORT DblKeyAccelTimerProc (
        HWND hWnd,          // handle of CWnd that called SetTimer
        UINT /*nMsg*/,      // WM_TIMER
		UINT_PTR nIDEvent,      // timer identification
        DWORD /*dwTime*/    // system time
    )
    {
        KillTimer(hWnd, nIDEvent);

        if (theApp.IsWaitingForSecondAccelKey())
        {
            int dblKeyAccelInx = theApp.GetDblKeyAccelInx();
            theApp.CancelWaitingForSecondAccelKey();

            std::vector<std::pair<Platform::Command,string> > commands;
            Platform::GUICommandDictionary::GetDblKeyCommnds(dblKeyAccelInx, commands);

            CMenu menu;
            menu.CreatePopupMenu();

            std::vector<std::pair<Platform::Command,string> >::const_iterator it = commands.begin();

            for (; it != commands.end(); ++it)
                menu.AppendMenu(MF_STRING|MF_ENABLED, it->first, Text::wstr(it->second).c_str());

            CRect rect;
            AfxGetMainWnd()->GetWindowRect(rect);

            //Platform::GUICommandDictionary::AddAccelDescriptionToMenu(menu.m_hMenu);
            menu.TrackPopupMenu(TPM_CENTERALIGN|TPM_VCENTERALIGN|TPM_RIGHTBUTTON,
                rect.left + rect.Width()/2, rect.top + rect.Height()/2, AfxGetMainWnd());
        }
    }


void CSQLToolsApp::OnDblKeyAccel (UINT nID)
{
    string desc;
    m_dblKeyAccelInx = nID - ID_APP_DBLKEYACCEL_FIRST;
    if (Platform::GUICommandDictionary::GetDblKeyDescription(m_dblKeyAccelInx, desc))
    {
        desc +=  " was pressed. Waiting for second key of chord...";
        Global::SetStatusText(desc.c_str(), TRUE);
        SetTimer(0, 0, 1000, DblKeyAccelTimerProc);
    }
}


BOOL CSQLToolsApp::PreTranslateMessage (MSG* pMsg)
{
    if (m_dblKeyAccelInx != -1)
    {
        Platform::Command commandId;
        Platform::VKey vkey = static_cast<Platform::VKey>(pMsg->wParam);

        if (pMsg->message == WM_KEYDOWN
        && Platform::GUICommandDictionary::GetDblKeyAccelCmdId(m_dblKeyAccelInx, vkey, commandId))
        {
            pMsg->message = WM_NULL;
            m_dblKeyAccelInx = -1;
            Global::SetStatusText("", TRUE);
            if (m_pMainWnd) m_pMainWnd->SendMessage(WM_COMMAND, commandId);
            return FALSE;
        }
        else if((pMsg->message == WM_KEYDOWN)
            || (pMsg->message == WM_COMMAND)
            || (pMsg->message == WM_SYSCOMMAND)
            || (pMsg->message > WM_MOUSEFIRST && pMsg->message <= WM_MOUSELAST))
        {
            string desc;
            Platform::GUICommandDictionary::GetDblKeyDescription(m_dblKeyAccelInx, desc, vkey);
            desc +=  "   is not an acceleration sequence.";
            Global::SetStatusText(desc.c_str(), TRUE);
            pMsg->message = WM_NULL;
            m_dblKeyAccelInx = -1;
            MessageBeep((UINT)-1);
            return FALSE;
        }
    }

    return CWinAppEx::PreTranslateMessage(pMsg);
}


BOOL CSQLToolsApp::AllowThisInstance ()
{
    if (!m_commandLineParser.GetReuseOption())
    {
        if (m_commandLineParser.GetStartOption() || m_commandLineParser.GetProfileOption())
            return TRUE;

        if (COEDocument::GetSettingsCatalog().GetGlobalSettings()->GetAllowMultipleInstances())
            return TRUE;
    }

    const wchar_t* cszMutex = L"SQLane.SingleInstance";
    const wchar_t* cszError = L"Cannot connect to another program instance. ";

    m_hMutex = CreateMutex(NULL, FALSE, cszMutex);
    if (m_hMutex == NULL)
    {
        AfxMessageBox(CString(cszError) + "CreateMutex error.", MB_OK|MB_ICONHAND);
        return TRUE;
    }

    DWORD dwWaitResult = WaitForSingleObject(m_hMutex, 3000L);
    if (dwWaitResult == WAIT_TIMEOUT)
    {
        AfxMessageBox(CString(cszError) + " WaitForMutex timeout.", MB_OK|MB_ICONHAND);
        return TRUE;
    }

    HWND hAnother = FindWindow(CMDIMainFrame::m_cszClassName, NULL);

    if (hAnother)
    {
        CString buffer;
        m_commandLineParser.Pack(buffer);

        COPYDATASTRUCT cpdata;
        cpdata.dwData = SQLTOOLS_COPYDATA_ID;
        cpdata.cbData = buffer.GetLength() * sizeof(TCHAR); // FRM
        cpdata.lpData = (cpdata.cbData) ? (LPVOID)(LPCWSTR)buffer : NULL;

		DWORD_PTR dwResult = TRUE;
        if (SendMessageTimeout(
            hAnother,                       // handle to window
            WM_COPYDATA,                    // message
            0,                              // first message parameter
            (LPARAM)&cpdata,                // second message parameter
            SMTO_ABORTIFHUNG|SMTO_BLOCK,    // send options
            1500,                           // time-out duration
            &dwResult                       // return value for synchronous call
            )
        && dwResult == TRUE)
        {
            ::SetForegroundWindow(hAnother);
            if (::IsIconic(hAnother)) OpenIcon(hAnother);
            return FALSE;
        }
        else
            AfxMessageBox(CString(cszError) + L"Request ignored or timeout.", MB_OK|MB_ICONHAND);
    }

    return TRUE;
}

BOOL CSQLToolsApp::HandleAnotherInstanceRequest (COPYDATASTRUCT* pCopyDataStruct)
{
    try { EXCEPTION_FRAME;

        if (pCopyDataStruct->dwData == SQLTOOLS_COPYDATA_ID)
        {
            if (pCopyDataStruct->cbData)
            {
                m_commandLineParser.Unpack((LPCWSTR)pCopyDataStruct->lpData, pCopyDataStruct->cbData / sizeof(TCHAR)); // FRM
                PostThreadMessage(m_msgCommandLineProcess, 0, 0);
            }
            return TRUE;
        }
    }
    _DEFAULT_HANDLER_

    return FALSE;
}


afx_msg void CSQLToolsApp::OnCommandLineProcess (WPARAM, LPARAM)
{
    try { EXCEPTION_FRAME;

        m_commandLineParser.Process();

        if (m_commandLineParser.GetProfileOption())
            ConnectThroughDialog(m_commandLineParser.GetProfile());
        else if (m_commandLineParser.GetConnectOption())
        {
            //TODO#TEST: test re-connect from command line (check for an open transaction)

            std::string user, password, alias, port, sid, service, mode;

            if (m_commandLineParser.GetConnectionInfo(user, password, alias, port, sid, mode, service))
            {
                if (port.empty())
                    ConnectionTasks::SubmitConnectTask(user, password, alias,
                        ConnectionTasks::ToConnectionMode(mode), false, false, 3
                    );
                else
                    ConnectionTasks::SubmitConnectTask(user, password, alias,
                        port, !service.empty() ? service : sid, !service.empty(),
                        ConnectionTasks::ToConnectionMode(mode), false, false, 3
                    );
                //TODO#TEST: test if connect dialog shows if connection task above fails
            }
            else
                OnSqlConnect();
        }
    }
    _DEFAULT_HANDLER_
}
