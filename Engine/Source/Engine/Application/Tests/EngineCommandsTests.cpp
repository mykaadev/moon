#include "Application/Data/FApplicationDesc.h"
#include "Console/Library/FEngineCommands.h"
#include "Console/MConsole.h"
#include "Settings/MSettings.h"

#include <doctest/doctest.h>

TEST_CASE("-Exec can end with the command that clears the console")
{
    const char* const Arguments[] = {"Game", "-Exec=help;clear"};
    FApplicationDesc Desc;
    Desc.CommandLine = MCommandLine::Parse(2, Arguments);
    MSettings Settings;
    MConsole Console(Settings);
    FEngineCommands::RunStartCommands(Console, Desc);

    // Both commands ran: help printed, and clear took it away
    CHECK(Console.GetPrintCount() > 1);
    CHECK(Console.GetLines().IsEmpty());
}
