#include "Text/ByteSizeFormatter.h"

#include <doctest/doctest.h>

using Text::FormatByteSize;
using Text::FormatTenths;

TEST_CASE("FormatTenths_WhenGivenACountOfTenths_WritesOneDecimal")
{
    CHECK(FormatTenths(873) == "87.3");
    CHECK(FormatTenths(0) == "0.0");
    CHECK(FormatTenths(1000) == "100.0");
}

TEST_CASE("FormatByteSize_WhenTheSizeReachesAUnit_WritesItInTheLargestOne")
{
    CHECK(FormatByteSize(937459712ULL) == "894.0 MB");
    CHECK(FormatByteSize(1073741824ULL) == "1.0 GB");
    CHECK(FormatByteSize(1099511627776ULL) == "1.0 TB");
    CHECK(FormatByteSize(1048576000ULL) == "1000.0 MB");
}

TEST_CASE("FormatByteSize_WhenTheSizeIsBelowOneKilobyte_WritesItInKilobytes")
{
    CHECK(FormatByteSize(0) == "0.0 KB");
    CHECK(FormatByteSize(512) == "0.5 KB");
}
