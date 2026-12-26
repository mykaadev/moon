#include "Application/Libraries/LApplicationCommandLineLibrary.h"
#include "Application/Types/FApplicationDesc.h"
#include "Assets/Libraries/LAssetFileLibrary.h"
#include "CLI/Session/Objects/MCliSession.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"

#include <doctest/doctest.h>

TEST_CASE("An explicit missing CLI scene never falls back to the startup scene")
{
    const FString Directory = LPathLibrary::Combine(LFileSystemLibrary::GetTempDirectory(), FString::Format("MoonCliTest-{}", FGuid::NewGuid()));
    REQUIRE(LFileSystemLibrary::CreateDirectories(Directory).IsOk());
    struct FCleanup final
    {
        FString Path;
        ~FCleanup() { (void)LFileSystemLibrary::DeleteDirectoryRecursively(Path); }
    } Cleanup{Directory};

    const FAssetId Id = FAssetId::New();
    FAssetMeta Meta;
    Meta.Id = Id;
    Meta.Type = "Scene";
    REQUIRE(LAssetFileLibrary::Save(LPathLibrary::Combine(Directory, "Arena.asset"), Meta, "[Scene]\nFormat = 1\n").IsOk());
    MCliSession Session(Directory, "", false);
    REQUIRE(Session.Start().IsOk());

    FApplicationDesc Desc;
    Desc.StartupScene = Id;
    FCommandLine CommandLine;
    CommandLine.AddArguments("-Scene=Misspelled");
    REQUIRE(LApplicationCommandLineLibrary::Apply(Desc, CommandLine).IsOk());
    CHECK(Session.OpenScene(Desc).IsError());
    CHECK(Session.GetScene().IsUntitled());

    FApplicationDesc MissingId;
    FCommandLine IdCommand;
    IdCommand.AddArguments(FString::Format("-Scene={}", FAssetId::New()));
    REQUIRE(LApplicationCommandLineLibrary::Apply(MissingId, IdCommand).IsOk());
    CHECK(Session.OpenScene(MissingId).IsError());

    FApplicationDesc Empty;
    FCommandLine EmptyCommand;
    EmptyCommand.AddArguments("-Scene");
    REQUIRE(LApplicationCommandLineLibrary::Apply(Empty, EmptyCommand).IsOk());
    CHECK(Session.OpenScene(Empty).IsError());

    FApplicationDesc Valid;
    FCommandLine ValidCommand;
    ValidCommand.AddArguments("-Scene=Arena");
    REQUIRE(LApplicationCommandLineLibrary::Apply(Valid, ValidCommand).IsOk());
    REQUIRE(Session.OpenScene(Valid).IsOk());
    CHECK_FALSE(Session.GetScene().IsUntitled());
    CHECK(Valid.StartupScene == Id);
    CHECK(Session.OpenScene(Desc).IsError());
    CHECK_FALSE(Session.GetScene().IsUntitled());
}
