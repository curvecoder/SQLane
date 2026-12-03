// WriteSettings: the DDL generation preferences, read directly through their public members and streamed to
// the settings files by name through GetAwareCollection().
#include "MetaDictionary/MetaSettings.h"

#include <doctest/doctest.h>

#include <string>
#include <vector>

using OraMetaDict::WriteSettings;

namespace {

class WriteSettingsFixture {
public:
    WriteSettings& Settings() { return m_settings; }

    static std::vector<std::string> Names()
    {
        std::vector<std::string> names;
        for (const auto* aware : WriteSettings::GetAwareCollection()) {
            names.push_back(aware->getName());
        }
        return names;
    }

    [[nodiscard]] std::vector<std::string> Values() const
    {
        std::vector<std::string> values;
        for (const auto* aware : WriteSettings::GetAwareCollection()) {
            std::string value;
            aware->getAsString(m_settings, value);
            values.push_back(value);
        }
        return values;
    }

    void Set(const std::string& name, const char* value)
    {
        for (const auto* aware : WriteSettings::GetAwareCollection()) {
            if (aware->getName() == name) {
                aware->setAsString(m_settings, value);
            }
        }
    }

    void InitializeAll()
    {
        for (const auto* aware : WriteSettings::GetAwareCollection()) {
            aware->initialize(m_settings);
        }
    }

private:
    WriteSettings m_settings;
};

std::vector<std::string> ExpectedNames()
{
    return {"Comments",
            "Grants",
            "LowerNames",
            "ShemaName",
            "SQLPlusCompatibility",
            "GeneratePrompts",
            "CommentsAfterColumn",
            "CommentsPos",
            "Constraints",
            "Indexes",
            "NoStorageForConstraint",
            "StorageClause",
            "AlwaysPutTablespace",
            "TableDefinition",
            "Triggers",
            "SequnceWithStart",
            "ViewWithTriggers",
            "ViewWithForce",
            "EndOfShortStatement",
            "StorageSubstitutedClause",
            "AlwaysWriteColumnLengthSematics"};
}

std::vector<std::string> DefaultValues()
{
    return {"1", "1", "1", "0", "1", "1", "0", "48", "1", "1", "0",
            "1", "0", "1", "1", "0", "1", "0", ";",  "0", "0"};
}

} // namespace

TEST_CASE_FIXTURE(WriteSettingsFixture, "WriteSettings_WhenConstructed_HoldsTheDefaultPreferences")
{
    CHECK(Settings().m_Comments);
    CHECK(Settings().m_Grants);
    CHECK(Settings().m_LowerNames);
    CHECK_FALSE(Settings().m_ShemaName);
    CHECK(Settings().m_SQLPlusCompatibility);
    CHECK(Settings().m_GeneratePrompts);
    CHECK_FALSE(Settings().m_CommentsAfterColumn);
    CHECK(Settings().m_CommentsPos == 48);
    CHECK(Settings().m_Constraints);
    CHECK(Settings().m_Indexes);
    CHECK_FALSE(Settings().m_NoStorageForConstraint);
    CHECK(Settings().m_StorageClause == 1);
    CHECK_FALSE(Settings().m_AlwaysPutTablespace);
    CHECK(Settings().m_TableDefinition);
    CHECK(Settings().m_Triggers);
    CHECK_FALSE(Settings().m_SequnceWithStart);
    CHECK(Settings().m_ViewWithTriggers);
    CHECK_FALSE(Settings().m_ViewWithForce);
    CHECK(Settings().m_EndOfShortStatement == ";");
    CHECK_FALSE(Settings().m_StorageSubstitutedClause);
    CHECK_FALSE(Settings().m_AlwaysWriteColumnLengthSematics);
}

TEST_CASE_FIXTURE(WriteSettingsFixture,
                  "GetAwareCollection_WhenListed_NamesEveryPreferenceInDeclarationOrder")
{
    CHECK(Names() == ExpectedNames());
}

TEST_CASE_FIXTURE(WriteSettingsFixture, "GetAsString_WhenSettingsAreNew_WritesDefaultsAsText")
{
    CHECK(Values() == DefaultValues());
}

TEST_CASE_FIXTURE(WriteSettingsFixture, "SetAsString_WhenGivenText_ParsesIntoTheMember")
{
    Set("Comments", "0");
    Set("ShemaName", "2");
    Set("CommentsPos", "60");
    Set("StorageClause", "abc");
    Set("EndOfShortStatement", "\n/");

    CHECK_FALSE(Settings().m_Comments);
    CHECK(Settings().m_ShemaName);
    CHECK(Settings().m_CommentsPos == 60);
    CHECK(Settings().m_StorageClause == 0);
    CHECK(Settings().m_EndOfShortStatement == "\n/");
}

TEST_CASE_FIXTURE(WriteSettingsFixture, "SetAsString_WhenTextIsNull_SetsFalseOrZero")
{
    Set("Grants", nullptr);
    Set("CommentsPos", nullptr);

    CHECK_FALSE(Settings().m_Grants);
    CHECK(Settings().m_CommentsPos == 0);
}

TEST_CASE_FIXTURE(WriteSettingsFixture, "Initialize_WhenMembersWereChanged_RestoresTheDefaults")
{
    Settings().m_Comments = false;
    Settings().m_CommentsPos = 7;
    Settings().m_EndOfShortStatement = "\n/";

    InitializeAll();

    CHECK(Values() == DefaultValues());
}

TEST_CASE_FIXTURE(WriteSettingsFixture, "WriteSettings_WhenCopied_KeepsTheChangedValues")
{
    Settings().m_ViewWithForce = true;
    Settings().m_EndOfShortStatement = "\n/";

    const WriteSettings copy = Settings();

    CHECK(copy.m_ViewWithForce);
    CHECK(copy.m_EndOfShortStatement == "\n/");
}

TEST_CASE_FIXTURE(WriteSettingsFixture, "IsStorageEnabled_WhenStorageClauseVaries_FollowsTheRadioIndex")
{
    Settings().m_StorageClause = 0;
    const bool disabledEnabled = Settings().IsStorageEnabled();
    const bool disabledAlways = Settings().IsStorageAlways();
    Settings().m_StorageClause = 1;
    const bool overridesEnabled = Settings().IsStorageEnabled();
    const bool overridesAlways = Settings().IsStorageAlways();
    Settings().m_StorageClause = 2;

    CHECK_FALSE(disabledEnabled);
    CHECK_FALSE(disabledAlways);
    CHECK(overridesEnabled);
    CHECK_FALSE(overridesAlways);
    CHECK(Settings().IsStorageEnabled());
    CHECK(Settings().IsStorageAlways());
}
