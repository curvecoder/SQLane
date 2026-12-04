// The languages the application ships, loaded for the tests that write DDL text.
#include "ShippedLanguages.h"

#include "OpenEditor/OELanguage.h"
#include "OpenEditor/OELanguageXmlStreamer.h"

ShippedLanguages::ShippedLanguages()
{
    OpenEditor::LanguagesCollection languages;
    OpenEditor::LanguageXmlStreamer(SQLTOOLS_LANGUAGES_XML) >> languages;
}
