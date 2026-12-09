// The colours of the Hub: a white surface with light grey rules, as SQLane's Windows 11 look. In high
// contrast every colour is the one the system gives for its role, so that the Hub follows the theme chosen.

#pragma once

namespace HubColors
{
    inline bool UsesSystemColors()
    {
        HIGHCONTRASTW contrast = { sizeof contrast };
        return ::SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof contrast, &contrast, 0) && (contrast.dwFlags & HCF_HIGHCONTRASTON) != 0;
    }

    inline COLORREF Pick(COLORREF flat, int systemColor)
    {
        return UsesSystemColors() ? ::GetSysColor(systemColor) : flat;
    }

    inline COLORREF Surface() { return Pick(RGB(255, 255, 255), COLOR_WINDOW); }
    inline COLORREF Rule() { return Pick(RGB(229, 229, 229), COLOR_BTNSHADOW); }
    inline COLORREF FieldBorder() { return Pick(RGB(212, 212, 212), COLOR_BTNSHADOW); }
    inline COLORREF Hover() { return Pick(RGB(242, 242, 242), COLOR_BTNFACE); }
    inline COLORREF Text() { return Pick(RGB(26, 26, 26), COLOR_WINDOWTEXT); }
    inline COLORREF MutedText() { return Pick(RGB(110, 110, 110), COLOR_GRAYTEXT); }
    inline COLORREF Accent() { return Pick(RGB(0, 103, 192), COLOR_HIGHLIGHT); }
}
