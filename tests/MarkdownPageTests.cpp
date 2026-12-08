#include "Markdown/MarkdownPage.h"

#include <doctest/doctest.h>

#include <string>

using Markdown::PageTheme;
using Markdown::RenderMarkdownPage;
using Markdown::ThemeForBackground;

namespace {

bool Contains(const std::string& text, const std::string& part)
{
    return text.find(part) != std::string::npos;
}

} // namespace

TEST_CASE("RenderMarkdownPage_WhenHeading_WritesHeadingElement")
{
    const std::string page = RenderMarkdownPage("report", PageTheme::Light, "# Health report\n");

    CHECK(Contains(page, "<h1>Health report</h1>"));
}

TEST_CASE("RenderMarkdownPage_WhenGithubTable_WritesTableWithHeaderAndRows")
{
    const std::string markdown = "| Tablespace | Used |\n|---|---:|\n| USERS | 42 % |\n";

    const std::string page = RenderMarkdownPage("report", PageTheme::Light, markdown);

    CHECK(Contains(page, "<table>"));
    CHECK(Contains(page, "<th>Tablespace</th>"));
    CHECK(Contains(page, "<td>USERS</td>"));
    CHECK(Contains(page, "<td align=\"right\">42 %</td>"));
}

TEST_CASE("RenderMarkdownPage_WhenTextHoldsScriptElement_WritesItAsText")
{
    const std::string page =
        RenderMarkdownPage("report", PageTheme::Light, "Object <script>alert(1)</script> is invalid\n");

    CHECK_FALSE(Contains(page, "<script>"));
    CHECK(Contains(page, "&lt;script&gt;"));
}

TEST_CASE("RenderMarkdownPage_Always_DeclaresUtf8AndPolicyThatBlocksScripts")
{
    const std::string page = RenderMarkdownPage("report", PageTheme::Light, "text\n");

    CHECK(page.rfind("<!DOCTYPE html>", 0) == 0);
    CHECK(Contains(page, "<meta charset=\"utf-8\">"));
    CHECK(Contains(page, "default-src 'none'"));
    CHECK_FALSE(Contains(page, "script-src"));
}

TEST_CASE("RenderMarkdownPage_WhenTitleHoldsMarkup_EscapesTitle")
{
    const std::string page = RenderMarkdownPage("a<b>&\"c\"", PageTheme::Light, "text\n");

    CHECK(Contains(page, "<title>a&lt;b&gt;&amp;&quot;c&quot;</title>"));
}

TEST_CASE("RenderMarkdownPage_WhenUtf8Text_KeepsCharacters")
{
    const std::string page = RenderMarkdownPage("report", PageTheme::Light,
                                                "Ann\xC3\xA9"
                                                "e\n");

    CHECK(Contains(page, "<p>Ann\xC3\xA9"
                         "e</p>"));
}

TEST_CASE("RenderMarkdownPage_WhenThemesDiffer_DeclaresMatchingColorScheme")
{
    const std::string light = RenderMarkdownPage("report", PageTheme::Light, "text\n");
    const std::string dark = RenderMarkdownPage("report", PageTheme::Dark, "text\n");

    CHECK(Contains(light, "color-scheme: light"));
    CHECK(Contains(dark, "color-scheme: dark"));
    CHECK(light != dark);
}

TEST_CASE("RenderMarkdownPage_WhenFencedCode_WritesPreformattedBlock")
{
    const std::string page =
        RenderMarkdownPage("report", PageTheme::Light, "```sql\nSELECT 1 FROM dual;\n```\n");

    CHECK(Contains(page, "<pre><code class=\"language-sql\">SELECT 1 FROM dual;\n</code></pre>"));
}

TEST_CASE("ThemeForBackground_WhenWhite_ReturnsLight")
{
    CHECK(ThemeForBackground(0x00FFFFFFU) == PageTheme::Light);
}

TEST_CASE("ThemeForBackground_WhenNearBlack_ReturnsDark")
{
    CHECK(ThemeForBackground(0x001E1E1EU) == PageTheme::Dark);
}

TEST_CASE("ThemeForBackground_WhenPureBlue_ReturnsDark")
{
    // Blue weighs least in the luminance: a full blue is a dark background.
    CHECK(ThemeForBackground(0x00FF0000U) == PageTheme::Dark);
}

TEST_CASE("ThemeForBackground_WhenPureGreen_ReturnsLight")
{
    CHECK(ThemeForBackground(0x0000FF00U) == PageTheme::Light);
}
