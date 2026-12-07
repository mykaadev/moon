#include "Console/MConsole.h"

#include <doctest/doctest.h>

// The text of the last output line
static FString GetLastLine(const MConsole& Console)
{
    REQUIRE(!Console.GetLines().IsEmpty());
    return Console.GetLines()[Console.GetLines().Num() - 1].Text;
}

TEST_CASE("Typing a setting's name shows it, and its name and a value change it in the console layer")
{
    MSettings Settings;
    const TSetting<bool> VSync = Settings.Register<bool>({.Name = "r.VSync", .Description = "Wait for the display"}, true);
    MConsole Console(Settings);

    Console.Execute("r.vsync");
    CHECK(Console.GetLines()[Console.GetLines().Num() - 2].Text.StartsWith("r.VSync = true"));
    CHECK(GetLastLine(Console) == "Wait for the display");

    Console.Execute("  r.VSync   off ");
    CHECK_FALSE(VSync.Get());
    CHECK(Settings.FindSetting("r.VSync")->Source == ESettingLayer::Console);
    CHECK(GetLastLine(Console) == "r.VSync = false");
    CHECK(Console.GetLines()[Console.GetLines().Num() - 1].Tone == EConsoleTone::Success);

    Console.Execute("r.VSync maybe");
    CHECK(Console.GetLines()[Console.GetLines().Num() - 1].Tone == EConsoleTone::Error);

    Console.Execute("reset r.VSync");
    CHECK(VSync.Get());
    CHECK(GetLastLine(Console).Contains("Default layer"));
}

TEST_CASE("A command gets the words after its name, and the longest matching name wins")
{
    MSettings Settings;
    MConsole Console(Settings);
    TArray<FString> Received;
    FString Ran;
    Console.RegisterCommand({.Name = "give", .Run = [&Ran](MConsole&, TArrayView<const FString>)
        {
            Ran = "give";
        }});
    Console.RegisterCommand({.Name = "give ore", .Arguments = "<count>", .bCheat = true, .Run = [&Ran, &Received](MConsole&, TArrayView<const FString> Arguments)
        {
            Ran = "give ore";
            for (const FString& Argument : Arguments)
            {
                Received.Add(Argument);
            }
        }});

    Console.Execute("GIVE ore 5 now");
#if ENGINE_BUILD_SHIPPING
    CHECK(Ran.IsEmpty());
    CHECK(GetLastLine(Console).Contains("cheat"));
#else
    CHECK(Ran == "give ore");
    CHECK(Received == TArray<FString>{"5", "now"});
#endif
    Console.Execute("give fuel");
    CHECK(Ran == "give");

    Console.Execute("teleport home");
    CHECK(GetLastLine(Console) == "Unknown command: teleport. Type help.");
}

TEST_CASE("Suggestions list commands, then settings, by the start of their name or of a part after a dot")
{
    MSettings Settings;
    (void)Settings.Register<float>({.Name = "ui.Scale", .Description = "Panel size"}, 1.0f);
    (void)Settings.Register<bool>({.Name = "r.VSync"}, true);
    MConsole Console(Settings);

    const TArray<FConsoleSuggestion> ForC = Console.GetSuggestions("c", 6);
    REQUIRE(ForC.Num() == 2);
    CHECK(ForC[0].Label == "clear");
    CHECK(ForC[1].Label == "cvars <prefix>");
    CHECK(ForC[1].Completion == "cvars ");

    const TArray<FConsoleSuggestion> ForSc = Console.GetSuggestions("sc", 6);
    REQUIRE(ForSc.Num() == 1);
    CHECK(ForSc[0].Label == "ui.Scale");
    CHECK(ForSc[0].Type == "float");
    CHECK(ForSc[0].Value == "1");
    CHECK(ForSc[0].Description == "Panel size");

    CHECK(Console.GetSuggestions("vsy", 6)[0].Completion == "r.VSync ");
    CHECK(Console.GetSuggestions("cvars ", 6).IsEmpty());
    CHECK(Console.GetSuggestions("", 6).IsEmpty());
    CHECK(Console.GetSuggestions("c", 1).Num() == 1);
}

TEST_CASE("The history keeps typed lines newest first, without repeats")
{
    MSettings Settings;
    MConsole Console(Settings);
    Console.Execute("help");
    Console.Execute("clear");
    Console.Execute("help");
    REQUIRE(Console.GetHistory().Num() == 2);
    CHECK(Console.GetHistory()[0] == "help");
    CHECK(Console.GetHistory()[1] == "clear");
}
