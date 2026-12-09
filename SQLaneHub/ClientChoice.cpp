#include "stdafx.h"
#include "ClientChoice.h"

using namespace ConnectProfiles;

void FillClientChoice(CComboBox& list, const wchar_t* noClient, const std::vector<OracleClient>& clients,
                      const std::wstring& selected)
{
    list.ResetContent();
    list.AddString(noClient);
    int chosen = 0;
    for (const OracleClient& client : clients)
    {
        const int index = list.AddString(client.name.c_str());
        if (client.name == selected)
            chosen = index;
    }
    if (!selected.empty() && !FindOracleClient(clients, selected))
        chosen = list.AddString(selected.c_str());
    list.SetCurSel(chosen);
}

std::wstring ChosenClient(const CComboBox& list)
{
    const int index = list.GetCurSel();
    if (index <= 0)
        return std::wstring();
    CString name;
    list.GetLBText(index, name);
    return std::wstring(name);
}
