// MetaSequence: the CREATE SEQUENCE statement of a sequence, and the options of an identity column, written
// only where they differ from the defaults of Oracle.
#include "MetaDictionary/MetaDictionary.h"
#include "MetaDictionary/MetaSequence.h"
#include "MetaDictionary/MetaSettings.h"
#include "MetaDictionary/TextOutput.h"
#include "ShippedLanguages.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <string>

using OraMetaDict::Dictionary;
using OraMetaDict::Sequence;
using OraMetaDict::TextOutputInMEM;
using OraMetaDict::WriteSettings;

namespace {

class SequenceFixture {
public:
    WriteSettings& Settings() { return m_settings; }

    Sequence& AddSequence(const char* owner, const char* name)
    {
        Sequence& sequence = m_dict.CreateSequence(owner, name);
        sequence.SetOwner(owner);
        sequence.SetName(name);
        sequence.m_strMinValue = "1";
        sequence.m_strMaxValue = "9999999999999999999999999999";
        sequence.m_strIncrementBy = "1";
        sequence.m_strCacheSize = "20";
        sequence.m_strLastNumber = "1";
        return sequence;
    }

    std::string Text(const Sequence& sequence)
    {
        m_out.Erase();
        sequence.Write(m_out, m_settings);
        return {m_out.GetData(), static_cast<std::size_t>(m_out.GetLength())};
    }

private:
    ShippedLanguages m_languages;
    TextOutputInMEM m_out{false};
    WriteSettings m_settings;
    Dictionary m_dict;
};

} // namespace

TEST_CASE("Sequence_Write_WhenDefaultsAreKept_WritesEveryOptionWithPrompt")
{
    SequenceFixture fixture;
    const Sequence& sequence = fixture.AddSequence("SCOTT", "EMP_SEQ");

    CHECK(fixture.Text(sequence) == "PROMPT CREATE SEQUENCE EMP_SEQ\n"
                                    "CREATE SEQUENCE EMP_SEQ\n"
                                    "  MINVALUE 1\n"
                                    "  MAXVALUE 9999999999999999999999999999\n"
                                    "  INCREMENT BY 1\n"
                                    "  NOCYCLE\n"
                                    "  NOORDER\n"
                                    "  CACHE 20\n"
                                    "/\n"
                                    "\n");
}

TEST_CASE("Sequence_Write_WhenNotSqlPlusCompatible_PutsSequenceOnItsOwnLine")
{
    SequenceFixture fixture;
    const Sequence& sequence = fixture.AddSequence("SCOTT", "EMP_SEQ");
    fixture.Settings().m_SQLPlusCompatibility = false;
    fixture.Settings().m_GeneratePrompts = false;
    fixture.Settings().m_ShemaName = true;

    CHECK(fixture.Text(sequence) == "CREATE\n"
                                    "SEQUENCE SCOTT.EMP_SEQ\n"
                                    "  MINVALUE 1\n"
                                    "  MAXVALUE 9999999999999999999999999999\n"
                                    "  INCREMENT BY 1\n"
                                    "  NOCYCLE\n"
                                    "  NOORDER\n"
                                    "  CACHE 20\n"
                                    "/\n"
                                    "\n");
}

TEST_CASE("Sequence_Write_WhenStartCycleOrderAndNoCache_WritesThem")
{
    SequenceFixture fixture;
    Sequence& sequence = fixture.AddSequence("SCOTT", "EMP_SEQ");
    sequence.m_strLastNumber = "41";
    sequence.m_bCycleFlag = true;
    sequence.m_bOrderFlag = true;
    sequence.m_strCacheSize = "0";
    fixture.Settings().m_SequnceWithStart = true;
    fixture.Settings().m_GeneratePrompts = false;

    CHECK(fixture.Text(sequence) == "CREATE SEQUENCE EMP_SEQ\n"
                                    "  MINVALUE 1\n"
                                    "  MAXVALUE 9999999999999999999999999999\n"
                                    "  INCREMENT BY 1\n"
                                    "  START WITH 41\n"
                                    "  CYCLE\n"
                                    "  ORDER\n"
                                    "  NOCACHE\n"
                                    "/\n"
                                    "\n");
}

TEST_CASE("Sequence_Properties_WhenCreated_IsGrantableAndNotGenerated")
{
    SequenceFixture fixture;
    const Sequence& sequence = fixture.AddSequence("SCOTT", "EMP_SEQ");

    CHECK(sequence.IsGrantable());
    CHECK_FALSE(sequence.IsGenerated());
    CHECK_FALSE(sequence.m_bCycleFlag);
    CHECK_FALSE(sequence.m_bOrderFlag);
    CHECK(std::string(sequence.GetTypeStr()) == "SEQUENCE");
}

TEST_CASE("Sequence_GetIdentityOptions_WhenDefaultsAreKept_ReturnsEmpty")
{
    SequenceFixture fixture;
    const Sequence& sequence = fixture.AddSequence("SCOTT", "EMP_SEQ");
    fixture.Settings().m_SequnceWithStart = true;

    CHECK(sequence.GetIdentityOptions(fixture.Settings()).empty());
}

TEST_CASE("Sequence_GetIdentityOptions_WhenEveryOptionDiffers_ReturnsThemInOrder")
{
    SequenceFixture fixture;
    Sequence& sequence = fixture.AddSequence("SCOTT", "EMP_SEQ");
    sequence.m_strMinValue = "5";
    sequence.m_strMaxValue = "1000";
    sequence.m_strIncrementBy = "5";
    sequence.m_strLastNumber = "100";
    sequence.m_bCycleFlag = true;
    sequence.m_bOrderFlag = true;
    sequence.m_strCacheSize = "50";
    fixture.Settings().m_SequnceWithStart = true;

    CHECK(sequence.GetIdentityOptions(fixture.Settings()) ==
          "MINVALUE 5 MAXVALUE 1000 INCREMENT BY 5 START WITH 100 CYCLE ORDER CACHE 50");
}

TEST_CASE("Sequence_GetIdentityOptions_WhenStartIsNotWritten_LeavesItOut")
{
    SequenceFixture fixture;
    Sequence& sequence = fixture.AddSequence("SCOTT", "EMP_SEQ");
    sequence.m_strLastNumber = "100";
    sequence.m_strCacheSize = "0";

    CHECK(sequence.GetIdentityOptions(fixture.Settings()) == "NOCACHE");
}

TEST_CASE("Sequence_GetIdentityOptions_WhenOnlyOneOptionDiffers_ReturnsItAlone")
{
    SequenceFixture fixture;
    Sequence& sequence = fixture.AddSequence("SCOTT", "EMP_SEQ");
    sequence.m_strIncrementBy = "10";

    CHECK(sequence.GetIdentityOptions(fixture.Settings()) == "INCREMENT BY 10");

    sequence.m_strIncrementBy = "1";
    sequence.m_bOrderFlag = true;
    CHECK(sequence.GetIdentityOptions(fixture.Settings()) == "ORDER");

    sequence.m_bOrderFlag = false;
    sequence.m_strMaxValue = "99";
    CHECK(sequence.GetIdentityOptions(fixture.Settings()) == "MAXVALUE 99");
}
