// MetaColumn: the columns of tables, clusters and object types, and the data type they write in a DDL
// statement (length, precision and scale, character length semantics).
#include "MetaDictionary/MetaColumn.h"
#include "MetaDictionary/MetaSettings.h"

#include <doctest/doctest.h>

#include <string>

using OraMetaDict::Column;
using OraMetaDict::TabColumn;
using OraMetaDict::WriteSettings;

namespace {

void UseCharSemantics(Column& column)
{
    column.m_charLengthSemantics = OraMetaDict::CharLengthSemantics::Char;
}

void UseCharSemanticsByDefault(Column& column)
{
    column.m_defCharLengthSemantics = OraMetaDict::CharLengthSemantics::Char;
}

bool UsesByteSemantics(const Column& column)
{
    return column.m_charLengthSemantics == OraMetaDict::CharLengthSemantics::Byte &&
           column.m_defCharLengthSemantics == OraMetaDict::CharLengthSemantics::Byte;
}

// The size of a data type as the database gives it: -1 for a precision or a scale it does not give.
struct DataSize {
    int length;
    int precision;
    int scale;
};

class ColumnSpec {
public:
    ColumnSpec(const char* type, DataSize size)
    {
        m_column.m_strDataType = type;
        m_column.m_nDataLength = size.length;
        m_column.m_nDataPrecision = size.precision;
        m_column.m_nDataScale = size.scale;
    }

    Column& Get() { return m_column; }

    [[nodiscard]] std::string Spec(bool alwaysWriteSemantics = false) const
    {
        WriteSettings settings;
        settings.m_AlwaysWriteColumnLengthSematics = alwaysWriteSemantics;
        std::string spec;
        m_column.GetSpecString(spec, settings);
        return spec;
    }

private:
    Column m_column;
};

} // namespace

TEST_CASE("Column_WhenCreated_IsEmptyNotNullableWithByteSemantics")
{
    const Column column;

    CHECK(column.m_strColumnName.empty());
    CHECK(column.m_strDataType.empty());
    CHECK(column.m_nDataPrecision == 0);
    CHECK(column.m_nDataScale == 0);
    CHECK(column.m_nDataLength == 0);
    CHECK_FALSE(column.m_bNullable);
    CHECK(UsesByteSemantics(column));
}

TEST_CASE("TabColumn_WhenCreated_IsNeitherVirtualNorIdentity")
{
    const TabColumn column;

    CHECK_FALSE(column.m_bVirtual);
    CHECK_FALSE(column.m_bIdentity);
    CHECK(column.m_strDataDefault.empty());
    CHECK(column.m_strComments.empty());
    CHECK(column.m_strSequenceName.empty());
    CHECK(column.m_strIndentityGenerationType.empty());
}

TEST_CASE("GetSpecString_WhenTypeHasLength_WritesLength")
{
    CHECK(ColumnSpec("VARCHAR2", {30, -1, -1}).Spec() == "VARCHAR2(30)");
    CHECK(ColumnSpec("CHAR", {1, -1, -1}).Spec() == "CHAR(1)");
    CHECK(ColumnSpec("NVARCHAR2", {20, -1, -1}).Spec() == "NVARCHAR2(20)");
    CHECK(ColumnSpec("NCHAR", {2, -1, -1}).Spec() == "NCHAR(2)");
    CHECK(ColumnSpec("RAW", {16, -1, -1}).Spec() == "RAW(16)");
}

TEST_CASE("GetSpecString_WhenSemanticsDifferFromDefault_WritesThem")
{
    ColumnSpec varchar("VARCHAR2", {30, -1, -1});
    UseCharSemantics(varchar.Get());
    ColumnSpec charByDefault("CHAR", {4, -1, -1});
    UseCharSemanticsByDefault(charByDefault.Get());

    CHECK(varchar.Spec() == "VARCHAR2(30 CHAR)");
    CHECK(charByDefault.Spec() == "CHAR(4 BYTE)");
}

TEST_CASE("GetSpecString_WhenSemanticsAreAlwaysWritten_WritesThemForCharTypesOnly")
{
    CHECK(ColumnSpec("VARCHAR2", {30, -1, -1}).Spec(true) == "VARCHAR2(30 BYTE)");
    CHECK(ColumnSpec("CHAR", {1, -1, -1}).Spec(true) == "CHAR(1 BYTE)");
    CHECK(ColumnSpec("NVARCHAR2", {20, -1, -1}).Spec(true) == "NVARCHAR2(20)");
    CHECK(ColumnSpec("RAW", {16, -1, -1}).Spec(true) == "RAW(16)");
}

TEST_CASE("GetSpecString_WhenNumberHasPrecisionAndScale_WritesBoth")
{
    CHECK(ColumnSpec("NUMBER", {22, 10, 2}).Spec() == "NUMBER(10,2)");
    CHECK(ColumnSpec("NUMBER", {22, 5, 0}).Spec() == "NUMBER(5,0)");
}

TEST_CASE("GetSpecString_WhenNumberHasPrecisionOnly_WritesPrecision")
{
    CHECK(ColumnSpec("NUMBER", {22, 10, -1}).Spec() == "NUMBER(10)");
    CHECK(ColumnSpec("FLOAT", {22, 126, -1}).Spec() == "FLOAT(126)");
}

TEST_CASE("GetSpecString_WhenNumberHasScaleOnly_WritesInteger")
{
    CHECK(ColumnSpec("NUMBER", {22, -1, 0}).Spec() == "INTEGER");
}

TEST_CASE("GetSpecString_WhenNumberHasNeitherPrecisionNorScale_WritesTypeOnly")
{
    CHECK(ColumnSpec("NUMBER", {22, -1, -1}).Spec() == "NUMBER");
}

TEST_CASE("GetSpecString_WhenTypeHasNoSize_WritesTypeOnly")
{
    CHECK(ColumnSpec("DATE", {7, -1, -1}).Spec() == "DATE");
    CHECK(ColumnSpec("CLOB", {4000, -1, -1}).Spec() == "CLOB");
    CHECK(ColumnSpec("LONG RAW", {0, -1, -1}).Spec() == "LONG RAW");
}

TEST_CASE("GetSpecString_WhenTypeIsUnknown_WritesTypeOnly")
{
    CHECK(ColumnSpec("XMLTYPE", {2000, 10, 2}).Spec() == "XMLTYPE");
    CHECK(ColumnSpec("TIMESTAMP(6)", {11, -1, 6}).Spec() == "TIMESTAMP(6)");
}
