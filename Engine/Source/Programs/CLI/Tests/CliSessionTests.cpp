#include "Application/Data/FApplicationDesc.h"
#include "Application/Library/FApplicationCommandLine.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Session/MCliSession.h"

#include <doctest/doctest.h>

TEST_CASE("An explicit missing CLI scene never falls back to the startup scene")
{
    const FString Directory = FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("MoonCliTest-{}", FGuid::NewGuid()));
    REQUIRE(FFileSystem::CreateDirectories(Directory).IsOk());
    struct FCleanup final
    {
        FString Path;
        ~FCleanup() { (void)FFileSystem::DeleteDirectoryRecursively(Path); }
    } Cleanup{Directory};

    const FAssetId Id = FAssetId::New();
    const FString File = FPath::Combine(Directory, "Arena/Arena.scene");
    REQUIRE(FFileSystem::WriteTextFile(File, "[Scene]\nFormat = 1\n").IsOk());
    REQUIRE(FFileSystem::WriteTextFile(File + ".meta", FString::Format("[Asset]\nId = \"{}\"\nType = \"Scene\"\n", Id)).IsOk());
    MCliSession Session(Directory, "", false);
    REQUIRE(Session.Start().IsOk());

    FApplicationDesc Desc;
    Desc.StartupScene = Id;
    MCommandLine CommandLine;
    CommandLine.AddArguments("-Scene=Misspelled");
    REQUIRE(FApplicationCommandLine::Apply(Desc, CommandLine).IsOk());
    CHECK(Session.OpenScene(Desc).IsError());
    CHECK(Session.GetScene().IsUntitled());

    FApplicationDesc MissingId;
    MCommandLine IdCommand;
    IdCommand.AddArguments(FString::Format("-Scene={}", FAssetId::New()));
    REQUIRE(FApplicationCommandLine::Apply(MissingId, IdCommand).IsOk());
    CHECK(Session.OpenScene(MissingId).IsError());

    FApplicationDesc Empty;
    MCommandLine EmptyCommand;
    EmptyCommand.AddArguments("-Scene");
    REQUIRE(FApplicationCommandLine::Apply(Empty, EmptyCommand).IsOk());
    CHECK(Session.OpenScene(Empty).IsError());

    FApplicationDesc Valid;
    MCommandLine ValidCommand;
    ValidCommand.AddArguments("-Scene=Arena");
    REQUIRE(FApplicationCommandLine::Apply(Valid, ValidCommand).IsOk());
    REQUIRE(Session.OpenScene(Valid).IsOk());
    CHECK_FALSE(Session.GetScene().IsUntitled());
    CHECK(Valid.StartupScene == Id);
    CHECK(Session.OpenScene(Desc).IsError());
    CHECK_FALSE(Session.GetScene().IsUntitled());
}

TEST_CASE("-Size opens the window that large, and refuses what is not a size")
{
    FApplicationDesc Desc;
    MCommandLine CommandLine;
    CommandLine.AddArguments("-Size=1920x1080");
    REQUIRE(FApplicationCommandLine::Apply(Desc, CommandLine).IsOk());
    CHECK(Desc.WindowWidth == 1920);
    CHECK(Desc.WindowHeight == 1080);
    for (const char* const Wrong : {"-Size", "-Size=1920", "-Size=0x1080", "-Size=WidexHigh"})
    {
        FApplicationDesc Same;
        MCommandLine WrongLine;
        WrongLine.AddArguments(Wrong);
        CHECK(FApplicationCommandLine::Apply(Same, WrongLine).IsError());
        CHECK(Same.WindowWidth == 1280);
    }
}
