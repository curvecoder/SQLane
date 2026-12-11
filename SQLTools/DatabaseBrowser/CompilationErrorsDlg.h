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

// The objects the Schema Browser compiled that stay invalid, with the errors Oracle recorded, added on
// 2026-12-11. Load DDL closes the window and names the object to load, which the list loads as its own command.

#pragma once

#include "SchemaTools/CompilationErrors.h"

#include <optional>
#include <vector>

class CCompilationErrorsDlg : public CDialog
{
public:
    CCompilationErrorsDlg (std::vector<SchemaTools::CompilationOutcome> outcomes, CWnd* parent);

    // The object to load after IDOK.
    const std::optional<SchemaTools::CompiledObject>& ObjectToLoad () const { return m_objectToLoad; }

protected:
    BOOL OnInitDialog () override;
    void OnOK () override;

    afx_msg void OnCopy ();
    afx_msg void OnListDblClick (NMHDR*, LRESULT*);
    afx_msg void OnListItemChanged (NMHDR*, LRESULT*);
    DECLARE_MESSAGE_MAP()

private:
    // One row of the list: an error, or an invalid object without any.
    struct Row
    {
        const SchemaTools::CompilationOutcome* outcome;
        std::optional<SchemaTools::CompilationError> error;
    };

    void FillList ();
    std::optional<int> SelectedRow () const;

    std::vector<SchemaTools::CompilationOutcome> m_outcomes;
    std::vector<Row> m_rows;
    std::optional<SchemaTools::CompiledObject> m_objectToLoad;
    CListCtrl m_list;
};
