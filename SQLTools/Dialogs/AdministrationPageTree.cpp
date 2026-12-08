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
#include "Dialogs/AdministrationPageTree.h"
#include "Controls/PropTreeRows.h"
#include "HealthCheck/Thresholds.h"

using namespace Controls::PropTreeRows;

namespace {

// Group expansion state, kept across dialog re-openings.
BOOL s_healthExpanded = TRUE;
BOOL s_reclaimExpanded = TRUE;

// A terabyte: larger limits would leave nothing to look at on any database.
const int MaximumMegabytes = 1024 * 1024;

int ItemValue (CPropTreeItemEdit* item)
{
    int value = 0;
    item->GetItemValue(value);
    return value;
}

} // namespace

CAdministrationPageTree::CAdministrationPageTree (SQLToolsSettings& settings)
    : Controls::CPropTreePage(_T("SQLTools::Administration"), 0 /*no help topic*/),
      m_settings(settings)
{
}

void CAdministrationPageTree::BuildTree ()
{
    m_pHealthGroup = InsertGroup(m_tree, _T("Health report"),
        _T("The levels the health report compares its measures with. The report restates them, so that a reader knows what was measured."),
        s_healthExpanded);

    m_pTablespaceWarning = InsertNumberEdit(m_tree, m_pHealthGroup,
        _T("Tablespace used, warning (%)"),
        _T("Share of the maximum size of a tablespace, autoextend included, from which the report gives a warning."),
        m_settings.GetAdminTablespaceWarningPercent(), 1, 1, 99);

    m_pTablespaceCritical = InsertNumberEdit(m_tree, m_pHealthGroup,
        _T("Tablespace used, critical (%)"),
        _T("Share of the maximum size of a tablespace from which the finding is critical. It must be above the warning level."),
        m_settings.GetAdminTablespaceCriticalPercent(), 1, 2, 100);

    m_pPasswordExpiry = InsertNumberEdit(m_tree, m_pHealthGroup,
        _T("Password expiry warning (days)"),
        _T("Number of days before the password of an account expires from which the report names the account."),
        m_settings.GetAdminPasswordExpiryWarningDays(), 1, 1, 365);

    m_pReclaimGroup = InsertGroup(m_tree, _T("Reclaimable space"),
        _T("The limits under which the reclaimable space script leaves a segment or a data file out. The script restates them."),
        s_reclaimExpanded);

    m_pMinimumSegment = InsertNumberEdit(m_tree, m_pReclaimGroup,
        _T("Smallest segment looked at (MB)"),
        _T("Smaller segments are not measured: the measure costs more than they could give back."),
        m_settings.GetAdminReclaimMinimumSegmentMegabytes(), 10, 1, MaximumMegabytes);

    m_pMinimumPercent = InsertNumberEdit(m_tree, m_pReclaimGroup,
        _T("Smallest reclaimable share of a segment (%)"),
        _T("A segment is proposed for shrinking or moving only when at least this share of its size could be given back."),
        m_settings.GetAdminReclaimMinimumPercent(), 5, 1, 99);

    m_pMinimumFileGain = InsertNumberEdit(m_tree, m_pReclaimGroup,
        _T("Smallest gain on a data file (MB)"),
        _T("A data file is proposed for resizing only when it could give back at least this size."),
        m_settings.GetAdminReclaimMinimumFileGainMegabytes(), 10, 1, MaximumMegabytes);
}

// The rows clamp their values to their limits; only the order of the two tablespace levels is left to check.
BOOL CAdministrationPageTree::ApplyValues ()
{
    HealthCheck::Thresholds thresholds;
    thresholds.tablespaceWarningPercent = ItemValue(m_pTablespaceWarning);
    thresholds.tablespaceCriticalPercent = ItemValue(m_pTablespaceCritical);
    thresholds.passwordExpiryWarningDays = ItemValue(m_pPasswordExpiry);
    const std::string problem = HealthCheck::ThresholdsProblem(thresholds);
    if (!problem.empty())
    {
        AfxMessageBox(CString(problem.c_str()), MB_OK | MB_ICONSTOP);
        return FALSE;
    }

    // The sheet works on a copy of the settings, notified once after OK: hence notify = false.
    m_settings.SetAdminTablespaceWarningPercent(thresholds.tablespaceWarningPercent, false);
    m_settings.SetAdminTablespaceCriticalPercent(thresholds.tablespaceCriticalPercent, false);
    m_settings.SetAdminPasswordExpiryWarningDays(thresholds.passwordExpiryWarningDays, false);
    m_settings.SetAdminReclaimMinimumSegmentMegabytes(ItemValue(m_pMinimumSegment), false);
    m_settings.SetAdminReclaimMinimumPercent(ItemValue(m_pMinimumPercent), false);
    m_settings.SetAdminReclaimMinimumFileGainMegabytes(ItemValue(m_pMinimumFileGain), false);
    return TRUE;
}

void CAdministrationPageTree::SaveTreeState ()
{
    if (m_pHealthGroup)
        s_healthExpanded = m_pHealthGroup->IsExpanded();
    if (m_pReclaimGroup)
        s_reclaimExpanded = m_pReclaimGroup->IsExpanded();
}
