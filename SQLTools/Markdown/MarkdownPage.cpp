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

#include "Markdown/MarkdownPage.h"

#include <md4c-html.h>
#include <md4c.h>

#include <cstdint>
#include <string>

namespace Markdown {

namespace {

// Rec. 601 luma, in thousandths: under half of the full scale, the background is dark.
constexpr std::uint32_t RedWeight = 299;
constexpr std::uint32_t GreenWeight = 587;
constexpr std::uint32_t BlueWeight = 114;
constexpr std::uint32_t DarkLumaLimit = 128 * 1000;
constexpr std::uint32_t ChannelMask = 0xFFU;

constexpr const char* LightColors =
    "color-scheme: light; --text: #1f2328; --back: #ffffff; --muted: #59636e; "
    "--line: #d1d9e0; --code: #f6f8fa; --link: #0969da;";
constexpr const char* DarkColors = "color-scheme: dark; --text: #d1d7e0; --back: #1e1e1e; --muted: #9198a1; "
                                   "--line: #3d444d; --code: #2a2d31; --link: #4493f8;";

constexpr const char* PageStyle =
    "body { margin: 0; padding: 16px 24px; font: 14px/1.5 'Segoe UI', sans-serif; color: var(--text); "
    "background: var(--back); }\n"
    "h1, h2, h3 { margin: 1.2em 0 0.5em; line-height: 1.25; }\n"
    "h1 { font-size: 1.8em; border-bottom: 1px solid var(--line); padding-bottom: 0.3em; }\n"
    "h2 { font-size: 1.4em; border-bottom: 1px solid var(--line); padding-bottom: 0.3em; }\n"
    "a { color: var(--link); }\n"
    "table { border-collapse: collapse; margin: 0.8em 0; }\n"
    "th, td { border: 1px solid var(--line); padding: 4px 10px; }\n"
    "th { background: var(--code); }\n"
    "code, pre { font-family: Consolas, monospace; background: var(--code); }\n"
    "code { padding: 0.1em 0.3em; border-radius: 4px; }\n"
    "pre { padding: 10px 12px; overflow: auto; border-radius: 6px; }\n"
    "pre code { padding: 0; }\n"
    "blockquote { margin: 0.8em 0; padding: 0 1em; color: var(--muted); border-left: 4px solid var(--line); "
    "}\n"
    "hr { border: 0; border-top: 1px solid var(--line); }\n";

std::string EscapeText(const std::string& text)
{
    std::string escaped;
    escaped.reserve(text.size());
    for (const char character : text) {
        switch (character) {
        case '&':
            escaped += "&amp;";
            break;
        case '<':
            escaped += "&lt;";
            break;
        case '>':
            escaped += "&gt;";
            break;
        case '"':
            escaped += "&quot;";
            break;
        default:
            escaped += character;
            break;
        }
    }
    return escaped;
}

void AppendHtml(const MD_CHAR* text, MD_SIZE size, void* page)
{
    static_cast<std::string*>(page)->append(text, size);
}

std::string MarkdownBody(const std::string& markdown)
{
    std::string body;
    const int failed = md_html(markdown.data(), static_cast<MD_SIZE>(markdown.size()), AppendHtml, &body,
                               MD_DIALECT_GITHUB | MD_FLAG_NOHTML, MD_HTML_FLAG_SKIP_UTF8_BOM);
    // md4c fails only when memory runs out: the text is still shown, unformatted.
    if (failed != 0) {
        return "<pre>" + EscapeText(markdown) + "</pre>\n";
    }
    return body;
}

} // namespace

std::string RenderMarkdownPage(const std::string& title, PageTheme theme, const std::string& markdown)
{
    std::string page = "<!DOCTYPE html>\n<html>\n<head>\n<meta charset=\"utf-8\">\n"
                       // Styles inline, images inline: no script, no request out of the page.
                       "<meta http-equiv=\"Content-Security-Policy\" content=\"default-src 'none'; "
                       "style-src 'unsafe-inline'; img-src data:\">\n<title>";
    page += EscapeText(title);
    page += "</title>\n<style>\n:root { ";
    page += theme == PageTheme::Dark ? DarkColors : LightColors;
    page += " }\n";
    page += PageStyle;
    page += "</style>\n</head>\n<body>\n";
    page += MarkdownBody(markdown);
    page += "</body>\n</html>\n";
    return page;
}

PageTheme ThemeForBackground(std::uint32_t colorRef)
{
    const std::uint32_t red = colorRef & ChannelMask;
    const std::uint32_t green = (colorRef >> 8U) & ChannelMask;
    const std::uint32_t blue = (colorRef >> 16U) & ChannelMask;
    const std::uint32_t luma = (RedWeight * red) + (GreenWeight * green) + (BlueWeight * blue);
    return luma < DarkLumaLimit ? PageTheme::Dark : PageTheme::Light;
}

} // namespace Markdown
