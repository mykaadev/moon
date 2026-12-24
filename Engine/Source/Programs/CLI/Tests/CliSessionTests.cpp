#include "Assets/Library/FAssetFile.h"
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
    FAssetMeta Meta;
    Meta.Id = Id;
    Meta.Type = "Scene";
    REQUIRE(FAssetFile::Save(FPath::Combine(Directory, "Arena.asset"), Meta, "[Scene]\nFormat = 1\n").IsOk());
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

TEST_CASE("The CLI checks the translations of a project")
{
    const FString Directory = FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("MoonCliTest-{}", FGuid::NewGuid()));
    REQUIRE(FFileSystem::CreateDirectories(Directory).IsOk());
    {
        FAssetMeta Meta;
        Meta.Id = FAssetId::New();
        Meta.Type = "Language";
        REQUIRE(FAssetFile::Save(FPath::Combine(Directory, "French.asset"), Meta, "[Language]\nCode = \"fr\"\n").IsOk());
        MCliSession Session(Directory, "", false);
        REQUIRE(Session.Start().IsOk());
        CHECK(Session.Run("text.check"));
        CHECK(Session.Run("text.check --language=fr"));
        CHECK_FALSE(Session.Run("text.check --language=de"));
    }
    (void)FFileSystem::DeleteDirectoryRecursively(Directory);
}

TEST_CASE("-Size opens the window that large, and refuses what is not a size")
{
    FApplicationDesc Desc;
    Desc.bWindowSettings = true;
    CHECK(Desc.FollowsWindowSettings());
    MCommandLine CommandLine;
    CommandLine.AddArguments("-Size=1920x1080");
    REQUIRE(FApplicationCommandLine::Apply(Desc, CommandLine).IsOk());
    CHECK(Desc.WindowWidth == 1920);
    CHECK(Desc.WindowHeight == 1080);
    CHECK_FALSE(Desc.FollowsWindowSettings());
    for (const char* const Wrong : {"-Size", "-Size=1920", "-Size=0x1080", "-Size=WidexHigh"})
    {
        FApplicationDesc Same;
        MCommandLine WrongLine;
        WrongLine.AddArguments(Wrong);
        CHECK(FApplicationCommandLine::Apply(Same, WrongLine).IsError());
        CHECK(Same.WindowWidth == 1280);
    }
}

TEST_CASE("The window settings do nothing without a window and in automated runs")
{
    for (const char* const Argument : {"-Offscreen", "-ExitAfterFrames=10", "-Benchmark=1"})
    {
        FApplicationDesc Desc;
        Desc.bWindowSettings = true;
        MCommandLine CommandLine;
        CommandLine.AddArguments(Argument);
        REQUIRE(FApplicationCommandLine::Apply(Desc, CommandLine).IsOk());
        CHECK_FALSE(Desc.FollowsWindowSettings());
    }
}
