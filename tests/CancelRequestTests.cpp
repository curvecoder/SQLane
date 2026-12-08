#include "Threading/CancelRequest.h"

#include <doctest/doctest.h>

TEST_CASE("IsCancelRequested_WhenNothingRequested_ReturnsFalse")
{
    Threading::ClearCancelRequest();

    CHECK_FALSE(Threading::IsCancelRequested());
}

TEST_CASE("IsCancelRequested_AfterRequestCancel_ReturnsTrue")
{
    Threading::ClearCancelRequest();

    Threading::RequestCancel();

    CHECK(Threading::IsCancelRequested());
    Threading::ClearCancelRequest();
}

TEST_CASE("IsCancelRequested_AfterClearCancelRequest_ReturnsFalse")
{
    Threading::RequestCancel();

    Threading::ClearCancelRequest();

    CHECK_FALSE(Threading::IsCancelRequested());
}
