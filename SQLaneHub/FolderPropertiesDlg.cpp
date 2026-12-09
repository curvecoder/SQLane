#include "stdafx.h"
#include "FolderPropertiesDlg.h"

#include "ClientChoice.h"
#include "FolderColorRef.h"
#include "resource.h"

#include <utility>

using namespace ConnectProfiles;

BEGIN_MESSAGE_MAP(CFolderPropertiesDlg, CDialog)
    ON_WM_CTLCOLOR()
    ON_BN_CLICKED(IDC_FOLDER_CHOOSE, &CFolderPropertiesDlg::OnChoose)
    ON_BN_CLICKED(IDC_FOLDER_INHERIT, &CFolderPropertiesDlg::OnInherited)
END_MESSAGE_MAP()

CFolderPropertiesDlg::CFolderPropertiesDlg(CWnd* parent, std::wstring name, FolderLook look,
                                           std::optional<FolderColor> parentColor, std::vector<OracleClient> clients, Apply apply)
    : CDialog(IDD_FOLDER_PROPERTIES, parent),
      m_name(std::move(name)),
      m_look(std::move(look)),
      m_parentColor(parentColor),
      m_clients(std::move(clients)),
      m_apply(std::move(apply))
{
}

BOOL CFolderPropertiesDlg::OnInitDialog()
{
    CDialog::OnInitDialog();
    SetDlgItemText(IDC_FOLDER_NAME, m_name.c_str());
    auto* client = static_cast<CComboBox*>(GetDlgItem(IDC_FOLDER_CLIENT));
    FillClientChoice(*client, L"(none)", m_clients, m_look.defaultClient);
    ShowColor();
    return TRUE;
}

void CFolderPropertiesDlg::ShowColor()
{
    const std::optional<FolderColor> shown = m_look.color ? m_look.color : m_parentColor;
    m_swatch.DeleteObject();
    if (shown)
        m_swatch.CreateSolidBrush(ToColorRef(*shown));
    std::wstring text = L"None";
    if (shown)
        text = shown->ToString() + (m_look.color ? L"" : L", inherited");
    SetDlgItemText(IDC_FOLDER_COLOR_TEXT, text.c_str());
    GetDlgItem(IDC_FOLDER_SWATCH)->Invalidate();
    // A disabled button keeps no focus: the keyboard user would be left on nothing.
    CWnd* inherit = GetDlgItem(IDC_FOLDER_INHERIT);
    if (!m_look.color && GetFocus() == inherit)
        GotoDlgCtrl(GetDlgItem(IDC_FOLDER_CHOOSE));
    inherit->EnableWindow(m_look.color.has_value());
}

HBRUSH CFolderPropertiesDlg::OnCtlColor(CDC* dc, CWnd* window, UINT type)
{
    // The swatch is an empty static: the brush returned for it is its whole drawing.
    if (window->GetDlgCtrlID() != IDC_FOLDER_SWATCH || !m_swatch.GetSafeHandle())
        return CDialog::OnCtlColor(dc, window, type);
    return static_cast<HBRUSH>(m_swatch.GetSafeHandle());
}

void CFolderPropertiesDlg::OnChoose()
{
    const std::optional<FolderColor> shown = m_look.color ? m_look.color : m_parentColor;
    CColorDialog dialog(shown ? ToColorRef(*shown) : RGB(0, 0, 0), CC_FULLOPEN, this);
    if (dialog.DoModal() != IDOK)
        return;
    m_look.color = ToFolderColor(dialog.GetColor());
    ShowColor();
}

void CFolderPropertiesDlg::OnInherited()
{
    m_look.color.reset();
    ShowColor();
}

void CFolderPropertiesDlg::OnOK()
{
    CString name;
    GetDlgItemText(IDC_FOLDER_NAME, name);
    const auto* client = static_cast<const CComboBox*>(GetDlgItem(IDC_FOLDER_CLIENT));
    FolderLook look = m_look;
    look.defaultClient = ChosenClient(*client);
    if (!m_apply(std::wstring(name), look))
        return;
    CDialog::OnOK();
}
