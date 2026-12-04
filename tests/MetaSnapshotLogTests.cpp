// MetaSnapshotLog: the CREATE SNAPSHOT LOG statement of a table and its storage, or the SQL*Plus
// substitution variable that stands for it.
#include "MetaDictionary/MetaDictionary.h"
#include "MetaDictionary/MetaSettings.h"
#include "MetaDictionary/MetaSnapshotLog.h"
#include "MetaDictionary/TextOutput.h"
#include "ShippedLanguages.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <string>

using OraMetaDict::Dictionary;
using OraMetaDict::SnapshotLog;
using OraMetaDict::TextOutputInMEM;
using OraMetaDict::WriteSettings;

namespace {

class SnapshotLogFixture {
public:
    SnapshotLogFixture()
    {
        m_settings.m_GeneratePrompts = false;
        m_settings.m_SQLPlusCompatibility = false;
    }

    WriteSettings& Settings() { return m_settings; }

    SnapshotLog& AddSnapshotLog(const char* name)
    {
        SnapshotLog& log = m_dict.CreateSnapshotLog("SCOTT", name);
        log.SetOwner("SCOTT");
        log.SetName(name);
        return log;
    }

    std::string Text(const SnapshotLog& log)
    {
        m_out.Erase();
        const int headerLines = log.Write(m_out, m_settings);
        CHECK(headerLines == 0);
        return {m_out.GetData(), static_cast<std::size_t>(m_out.GetLength())};
    }

private:
    ShippedLanguages m_languages;
    TextOutputInMEM m_out{false};
    WriteSettings m_settings;
    Dictionary m_dict;
};

} // namespace

TEST_CASE("SnapshotLog_GetTypeStr_WhenCalled_ReturnsSnapshotLog")
{
    SnapshotLogFixture fixture;
    const SnapshotLog& log = fixture.AddSnapshotLog("EMP");

    CHECK(std::string(log.GetTypeStr()) == "SNAPSHOT LOG");
    CHECK_FALSE(log.IsGrantable());
    CHECK_FALSE(log.IsCode());
}

TEST_CASE("SnapshotLog_Write_WhenDefaultStorage_WritesTheStatementAlone")
{
    SnapshotLogFixture fixture;
    const SnapshotLog& log = fixture.AddSnapshotLog("EMP");

    CHECK(fixture.Text(log) == "CREATE\n"
                               "SNAPSHOT LOG ON EMP\n"
                               "/\n"
                               "\n");
}

TEST_CASE("SnapshotLog_Write_WhenPromptsSQLPlusAndSchema_WritesOneHeaderLine")
{
    SnapshotLogFixture fixture;
    fixture.Settings().m_GeneratePrompts = true;
    fixture.Settings().m_SQLPlusCompatibility = true;
    fixture.Settings().m_ShemaName = true;
    const SnapshotLog& log = fixture.AddSnapshotLog("EMP");

    CHECK(fixture.Text(log) == "PROMPT CREATE SNAPSHOT LOG ON SCOTT.EMP\n"
                               "CREATE SNAPSHOT LOG ON SCOTT.EMP\n"
                               "/\n"
                               "\n");
}

TEST_CASE("SnapshotLog_Write_WhenStorageDiffers_WritesTheStorage")
{
    SnapshotLogFixture fixture;
    SnapshotLog& log = fixture.AddSnapshotLog("EMP");
    log.m_strTablespaceName.Set("USERS");
    log.m_nPctFree.Set(20);

    CHECK(fixture.Text(log) == "CREATE\n"
                               "SNAPSHOT LOG ON EMP\n"
                               "  TABLESPACE USERS\n"
                               "  PCTFREE   20\n"
                               "/\n"
                               "\n");
}

TEST_CASE("SnapshotLog_Write_WhenStorageIsSubstituted_WritesTheVariableAfterTheStorage")
{
    SnapshotLogFixture fixture;
    fixture.Settings().m_StorageSubstitutedClause = true;
    SnapshotLog& log = fixture.AddSnapshotLog("EMP");
    log.m_strTablespaceName.Set("USERS");

    CHECK(fixture.Text(log) == "CREATE\n"
                               "SNAPSHOT LOG ON EMP\n"
                               "  TABLESPACE USERS\n"
                               "  &emp_st\n"
                               "/\n"
                               "\n");
}
