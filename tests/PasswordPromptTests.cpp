#include "ConnectData/PasswordPrompt.h"

#include <doctest/doctest.h>

using ConnectSecrets::ConnectTarget;
using ConnectSecrets::password_prompt;

TEST_CASE("password_prompt_WhenConnectingThroughAnAlias_NamesUserAtAlias")
{
    const ConnectTarget target{"ORCL", "", "", "", false};

    CHECK(password_prompt("scott", target) == "Enter password for \"scott@ORCL\":");
}

TEST_CASE("password_prompt_WhenConnectingDirectly_NamesUserAtHostPortAndSid")
{
    const ConnectTarget target{"", "localhost", "1521", "FREEPDB1", true};

    CHECK(password_prompt("sqlt_test", target) ==
          "Enter password for \"sqlt_test@localhost:1521:FREEPDB1\":");
}
