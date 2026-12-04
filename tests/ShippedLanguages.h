// The languages the application ships, loaded for the tests that write DDL text.
#pragma once

// TextOutput takes the SQL keywords from the PL/SQL language of the editor when it is constructed: a fixture
// declares this member before its text output.
struct ShippedLanguages {
    ShippedLanguages();
};
