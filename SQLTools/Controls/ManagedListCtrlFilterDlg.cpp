#include "stdafx.h"
#include "Controls/ScaledImageList.h"
#include "Controls/ScreenScale.h"
#include "ManagedListCtrlFilterDlg.h"

namespace Controls
{

CManagedListCtrlFilterDlg::CManagedListCtrlFilterDlg(CWnd* pParent, const CRect& colHeaderRect, 
    ListCtrlPresenter& listCtrlPresenter, int filterColumn)
: CDialog(CManagedListCtrlFilterDlg::IDD, pParent),
m_colHeaderRect(colHeaderRect),
m_listCtrlPresenter(listCtrlPresenter),
m_filterColumn(filterColumn),
m_operation(0)
{
    listCtrlPresenter.GetFilter(m_filter);
    m_value = m_filter.at(m_filterColumn).value.c_str();
}

CManagedListCtrlFilterDlg::~CManagedListCtrlFilterDlg()
{
}

void CManagedListCtrlFilterDlg::DoDataExchange(CDataExchange* pDX)
{
    CDialog::DoDataExchange(pDX);
    DDX_Control(pDX, IDC_MLF_LIST, m_valueList);
    DDX_Control(pDX, IDC_MLF_OPERATION, m_operationList);
    DDX_Control(pDX, IDC_MLF_COL_LIST, m_columnList);
    DDX_Text(pDX, IDC_MLF_LIST, m_value);
    DDX_CBIndex(pDX, IDC_MLF_OPERATION, m_operation);
}

BEGIN_MESSAGE_MAP(CManagedListCtrlFilterDlg, CDialog)
    ON_CBN_DBLCLK(IDC_MLF_LIST, OnCbnDblclk_List)
    ON_CBN_EDITCHANGE(IDC_MLF_LIST, OnCbnEditChange_List)
    ON_CBN_SELCHANGE(IDC_MLF_LIST, OnCbnSelChange_List)
    ON_BN_CLICKED(IDC_MLF_CLEAR, OnBnClicked_Clear)
    ON_BN_CLICKED(IDC_MLF_CLEAR_ALL, OnBnClicked_ClearAll)
    ON_CBN_SELCHANGE(IDC_MLF_COL_LIST, OnCbnSelChange_ColList)
    ON_BN_CLICKED(IDC_MLF_APPLY, OnBnClicked_Apply)
END_MESSAGE_MAP()

BOOL CManagedListCtrlFilterDlg::OnInitDialog()
{
    CDialog::OnInitDialog();

    try { EXCEPTION_FRAME;

        LoadScaledImageList(m_filterImage, IDB_MLIST_FILTER, 12, RGB(0,255,0));
        m_columnList.SetImageList(&m_filterImage);

        m_operationList.AddString(L"Contains");
        m_operationList.AddString(L"Starts with");
        m_operationList.AddString(L"Exactly matches");
        m_operationList.AddString(L"Not contain");
        m_operationList.SetCurSel(0);

        std::vector<std::wstring> headers; 
        m_listCtrlPresenter.GetColumnHeaders(headers);

        COMBOBOXEXITEM item;
        memset(&item, 0, sizeof(item));
        item.mask = CBEIF_TEXT;
        item.mask |= CBEIF_IMAGE|CBEIF_SELECTEDIMAGE;

        auto it = headers.begin();
        for (; it != headers.end(); ++it)
        {
            item.iSelectedImage = item.iImage = !item.iItem ? 0 : 1;
            item.pszText = (LPWSTR)it->c_str();
            m_columnList.InsertItem(&item);
            ++item.iItem;
        }

        m_columnList.SetCurSel(m_filterColumn);
        OnCbnSelChange_ColList();

        CRect rc;
        m_listCtrlPresenter.GetListCtrl().GetWindowRect(rc);
        SetWindowPos(0, rc.left + ScaleToScreen(40), rc.top + ScaleToScreen(80), 0, 0, SWP_NOSIZE|SWP_NOZORDER);
    }
    _COMMON_DEFAULT_HANDLER_

    return TRUE;
}

void CManagedListCtrlFilterDlg::OnCbnDblclk_List()
{
    OnOK();
}

void CManagedListCtrlFilterDlg::OnCbnEditChange_List()
{
    try { EXCEPTION_FRAME;

        CString buff;
        m_valueList.GetWindowText(buff);
        
        COMBOBOXEXITEM item;
        memset(&item, 0, sizeof(item));
        item.mask |= CBEIF_IMAGE|CBEIF_SELECTEDIMAGE;
        item.iSelectedImage = item.iImage = !buff.IsEmpty() ? 0 : 1;
        item.iItem = m_filterColumn;
        m_columnList.SetItem(&item);
        m_columnList.Invalidate();
    }
    _COMMON_DEFAULT_HANDLER_
}

void CManagedListCtrlFilterDlg::OnCbnSelChange_List()
{
    try { EXCEPTION_FRAME;

        CString buff;

        int inx = m_valueList.GetCurSel();
        if (inx != -1)
            m_valueList.GetLBText(inx, buff);
        
        COMBOBOXEXITEM item;
        memset(&item, 0, sizeof(item));
        item.mask |= CBEIF_IMAGE|CBEIF_SELECTEDIMAGE;
        item.iSelectedImage = item.iImage = !buff.IsEmpty() ? 0 : 1;
        item.iItem = m_filterColumn;
        m_columnList.SetItem(&item);
        m_columnList.Invalidate();
    }
    _COMMON_DEFAULT_HANDLER_
}

void CManagedListCtrlFilterDlg::OnBnClicked_Clear()
{
    try { EXCEPTION_FRAME;

        m_filter.at(m_filterColumn).value.clear();
        m_value.Empty();
        UpdateData(FALSE);

        updateColumnListIcons();
    }
    _COMMON_DEFAULT_HANDLER_
}

void CManagedListCtrlFilterDlg::OnBnClicked_ClearAll()
{
    try { EXCEPTION_FRAME;

        ListCtrlPresenter::FilterCollection::iterator it = m_filter.begin();
        for (; it != m_filter.end(); ++it)
            it->value.clear();
        
        m_value.Empty();
        UpdateData(FALSE);

        updateColumnListIcons();
    }
    _COMMON_DEFAULT_HANDLER_
}

void CManagedListCtrlFilterDlg::OnCbnSelChange_ColList()
{
    try { EXCEPTION_FRAME;

        UpdateData(TRUE);
        m_filter.at(m_filterColumn).value = m_value;
        m_filter.at(m_filterColumn).operation 
            = static_cast <ListCtrlPresenter::EFilterOperation>(m_operation);
        
        int col = m_columnList.GetCurSel();
        m_valueList.ResetContent();

        std::set<std::wstring> values; 
        m_listCtrlPresenter.GetColumnValues(col, values);

        auto it = values.begin();
        for (; it != values.end(); ++it)
            m_valueList.AddString(it->c_str());

        m_value = m_filter.at(col).value.c_str();
        m_operation = m_filter.at(col).operation;
        UpdateData(FALSE);

        int inx = m_valueList.FindStringExact(0, m_filter.at(col).value.c_str());
        if (inx != -1) m_valueList.SetCurSel(inx);

        m_filterColumn = col;

        updateColumnListIcons();
    }
    _COMMON_DEFAULT_HANDLER_
}

void CManagedListCtrlFilterDlg::updateColumnListIcons ()
{
    COMBOBOXEXITEM item;
    memset(&item, 0, sizeof(item));
    item.mask |= CBEIF_IMAGE|CBEIF_SELECTEDIMAGE;
    ListCtrlPresenter::FilterCollection::iterator it = m_filter.begin();
    for (; it != m_filter.end(); ++it)
    {
        item.iSelectedImage = item.iImage = !it->value.empty() ? 0 : 1;
        m_columnList.SetItem(&item);
        ++item.iItem;
    }
    m_columnList.Invalidate();
}

void CManagedListCtrlFilterDlg::OnBnClicked_Apply ()
{
    try { EXCEPTION_FRAME;

        UpdateData(TRUE);
        m_filter.at(m_filterColumn).value = m_value;
        m_filter.at(m_filterColumn).operation 
            = static_cast <ListCtrlPresenter::EFilterOperation>(m_operation);
        m_listCtrlPresenter.SetFilter(m_filter);
    }
    _COMMON_DEFAULT_HANDLER_
}

void CManagedListCtrlFilterDlg::OnOK()
{
    try { EXCEPTION_FRAME;

        CDialog::OnOK();
        m_filter.at(m_filterColumn).value = m_value;
        m_filter.at(m_filterColumn).operation 
            = static_cast <ListCtrlPresenter::EFilterOperation>(m_operation);
        m_listCtrlPresenter.SetFilter(m_filter);
    }
    _COMMON_DEFAULT_HANDLER_
}

}//namespace Controls


