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
