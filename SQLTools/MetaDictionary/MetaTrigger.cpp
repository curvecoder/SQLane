/*
    SQLTools is a tool for Oracle database developers and DBAs.
    Copyright (C) 1997-2015,2017 Aleksey Kochetov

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

// 30.11.2004 bug fix, trigger reverse-engineering fails if in OF clause if column name contains
// "ON_"/"_ON"/"_ON_" 09.01.2005 bug fix, trigger reverse-engineering fails if description contains comments
// 12.04.2005 bug fix #1181324, (ak) trigger reverse-engineering fails if description contains comments
// (again) 19.01.2006 B#1404162 - Trigger with CALL - unsupported syntax (tMk)

#include "MetaDictionary/MetaTrigger.h"

#include "COMMON/StringTransforms.h"
#include "MetaDictionary/DdlText.h"
#include "MetaDictionary/MetaSettings.h"
#include "MetaDictionary/TextOutput.h"
#include "SQLWorksheet/PlsSqlParser.h"

#include <cstdint>
#include <memory>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace OraMetaDict {

namespace {

// Reads the trigger name and the table name in the description of a trigger on a table or a view. The
// trigger name is what precedes the timing (BEFORE, AFTER, INSTEAD OF, or FOR for a compound trigger); the
// table name is the first name after ON, so that a column of the OF clause whose name contains ON is not
// taken for it. Each name is one token, or three for "owner" . "name".
class TriggerDescriptionAnalyzer final : public SyntaxAnalyser {
public:
    void Clear() override {}

    void PutToken(const Token& token) override
    {
        // A comment in the description is neither a name nor the ON keyword (bug #1181324).
        if (token.token == EToken::etEOL || token.token == EToken::etEOF ||
            token.token == EToken::etCOMMENT) {
            return;
        }
        switch (m_state) {
        case State::ReadingTriggerName:
            ReadTriggerName(token);
            break;
        case State::LookingForOn:
            if (token.token == EToken::etON) {
                m_state = State::ReadingTableName;
            }
            break;
        case State::ReadingTableName:
            ReadTableName(token);
            break;
        case State::Skipping:
            break;
        }
    }

    [[nodiscard]] const std::vector<Token>& TriggerName() const { return m_triggerName; }
    [[nodiscard]] const std::vector<Token>& TableName() const { return m_tableName; }

private:
    enum class State : std::uint8_t { ReadingTriggerName, LookingForOn, ReadingTableName, Skipping };

    void ReadTriggerName(const Token& token)
    {
        const bool timing = token.token == EToken::etBEFORE || token.token == EToken::etAFTER ||
                            token.token == EToken::etINSTEAD || token.token == EToken::etFOR;
        if (timing) {
            m_state = State::LookingForOn;
            return;
        }
        m_triggerName.push_back(token);
    }

    void ReadTableName(const Token& token)
    {
        if (m_tableName.size() == 1 && token.token != EToken::etDOT) {
            m_state = State::Skipping;
            return;
        }
        m_tableName.push_back(token);
        if (m_tableName.size() == 3) {
            m_state = State::Skipping;
        }
    }

    State m_state{State::ReadingTriggerName};
    std::vector<Token> m_triggerName;
    std::vector<Token> m_tableName;
};

TokenMapPtr DescriptionTokens()
{
    return std::make_shared<TokenMap>(TokenMap{
        {"'", EToken::etQUOTE},
        {"\"", EToken::etDOUBLE_QUOTE},
        {"(", EToken::etLEFT_ROUND_BRACKET},
        {")", EToken::etRIGHT_ROUND_BRACKET},
        {"-", EToken::etMINUS},
        {"/", EToken::etSLASH},
        {"*", EToken::etSTAR},
        {"ON", EToken::etON},
        {"BEFORE", EToken::etBEFORE},
        {"AFTER", EToken::etAFTER},
        {"INSTEAD", EToken::etINSTEAD},
        {".", EToken::etDOT},
        {"FOR", EToken::etFOR},
    });
}

// Where the trigger name ends and the table name starts and ends in the description.
struct DescriptionNames {
    Token triggerNameEnd;
    Token tableNameStart;
    Token tableNameEnd;
};

DescriptionNames AnalyzeDescription(const std::string& description)
{
    TriggerDescriptionAnalyzer analyzer;
    SimplePlsSqlParser parser(&analyzer, DescriptionTokens());
    std::istringstream in(description);
    std::string buffer;
    int line = 0;
    for (; std::getline(in, buffer); ++line) {
        parser.PutLine(line, buffer.c_str(), static_cast<int>(buffer.length()));
    }
    parser.PutEOF(line);

    if (analyzer.TriggerName().empty()) {
        throw std::runtime_error("Cannot parse trigger description: cannot extract trigger name!");
    }
    if (analyzer.TableName().empty()) {
        throw std::runtime_error("Cannot parse trigger description: cannot extract table name!");
    }
    return {analyzer.TriggerName().back(), analyzer.TableName().front(), analyzer.TableName().back()};
}

// Writes each line of the text on a line of its own; returns their number.
int PutLines(TextOutput& out, const std::string& text)
{
    std::istringstream in(text);
    std::string buffer;
    int lines = 0;
    while (std::getline(in, buffer)) {
        out.PutLine(buffer);
        ++lines;
    }
    return lines;
}

// The trigger name is qualified when the settings ask for it, or when the trigger is not in the schema of
// its table: the statement would otherwise create it there.
bool QualifiesTriggerName(const Trigger& trigger, const WriteSettings& settings)
{
    return settings.m_ShemaName || trigger.Owner() != trigger.m_strTableOwner;
}

int WritePrompt(const Trigger& trigger, TextOutput& out, const WriteSettings& settings)
{
    if (!settings.m_GeneratePrompts) {
        return 0;
    }
    out.PutIndent();
    out.Put("PROMPT CREATE OR REPLACE TRIGGER ");
    out.PutOwnerAndName(trigger.Owner(), trigger.Name(), QualifiesTriggerName(trigger, settings));
    out.NewLine();
    return 1;
}

// The description with the trigger and table names replaced by the names as the settings qualify them; what
// lies between and after them (timing, event, OF clause, FOR EACH ROW) is kept as it is.
int WriteTableTriggerHeader(const Trigger& trigger, const DescriptionNames& names, TextOutput& out,
                            const WriteSettings& settings)
{
    const std::string& description = trigger.m_strDescription;
    out.PutIndent();
    out.Put("CREATE OR REPLACE TRIGGER ");
    out.PutOwnerAndName(trigger.Owner(), trigger.Name(), QualifiesTriggerName(trigger, settings));

    std::istringstream between(Common::sub_str(description, names.triggerNameEnd.line,
                                               names.triggerNameEnd.endCol(), names.tableNameStart.line,
                                               names.tableNameStart.begCol()));
    std::string buffer;
    int lines = 0;
    for (int line = 0; std::getline(between, buffer); ++line) {
        if (line != 0) {
            out.NewLine();
            ++lines;
        }
        out.Put(buffer);
    }
    out.PutOwnerAndName(trigger.m_strTableOwner, trigger.m_strTableName, settings.m_ShemaName);
    return lines +
           PutLines(out, Common::sub_str(description, names.tableNameEnd.line, names.tableNameEnd.endCol()));
}

int WriteWhenClauseAndBody(const Trigger& trigger, TextOutput& out, const WriteSettings& settings)
{
    int lines = 0;
    if (!trigger.m_strWhenClause.empty()) {
        out.Put("WHEN (");
        out.Put(trigger.m_strWhenClause);
        out.PutLine(")");
        lines = count_lines(trigger.m_strWhenClause) + 1;
    }
    // B#1404162: the body of a CALL trigger is the procedure call alone.
    if (trigger.m_strActionType == "CALL") {
        out.Put("CALL ");
    }
    write_text_block(out, trigger.m_strTriggerBody, settings.m_SQLPlusCompatibility, false);
    out.PutLine("/");
    out.NewLine();
    return lines;
}

} // namespace

int Trigger::Write(TextOutput& out, const WriteSettings& settings) const
{
    // The description is analyzed before anything is written: an error leaves the output as it was.
    std::optional<DescriptionNames> names;
    if (m_strBaseObjectType == "TABLE" || m_strBaseObjectType == "VIEW") {
        names = AnalyzeDescription(m_strDescription);
    }

    int lines = WritePrompt(*this, out, settings);
    if (names) {
        lines += WriteTableTriggerHeader(*this, *names, out, settings);
    } else {
        out.PutIndent();
        out.Put("CREATE OR REPLACE TRIGGER ");
        lines += PutLines(out, m_strDescription);
    }
    return lines + WriteWhenClauseAndBody(*this, out, settings);
}

} // namespace OraMetaDict
