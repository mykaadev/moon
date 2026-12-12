#include "Application/Data/FApplicationDesc.h"
#include "Application/Data/FLogSettings.h"
#include "Application/Library/FApplicationCommandLine.h"
#include "Assets/MAssetKinds.h"
#include "Assets/MAssetRegistry.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Misc/FGuid.h"
#include "Misc/MCommandLine.h"
#include "Modules/FTestRegistries.h"
#include "Modules/MRegistries.h"

#include <doctest/doctest.h>

TEST_CASE("-Scene names the startup scene by id, or by name once the assets are known")
{
    const FString Content = FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("CommandLineTests-{}", FGuid::NewGuid()));
    const FString Folder = FPath::Combine(Content, "Scenes/Arena");
    const FAssetId Arena = FAssetId::New();
    REQUIRE(FFileSystem::CreateDirectories(Folder).IsOk());
    REQUIRE(FFileSystem::WriteTextFile(FPath::Combine(Folder, "Arena.scene"), "").IsOk());
    REQUIRE(FFileSystem::WriteTextFile(FPath::Combine(Folder, "Arena.scene.meta"),
        FString::Format("[Asset]\nId = \"{}\"\nType = \"Scene\"\n", Arena))
            .IsOk());
    const TResult<TUniquePtr<MAssetRegistry>> Assets = MAssetRegistry::Create(Content, FTestRegistries::GetLinked().Get<MAssetKinds>());
    REQUIRE(Assets.IsOk());
    const FAssetId Project = FAssetId::New();
    const auto Apply = [Project](FString Scene)
    {
        const char* const Arguments[] = {"Game", Scene.GetCStr()};
        FApplicationDesc Desc;
        Desc.StartupScene = Project;
        REQUIRE(FApplicationCommandLine::Apply(Desc, MCommandLine::Parse(2, Arguments)).IsOk());
        return Desc;
    };

    // An id is the startup scene at once
    FApplicationDesc ById = Apply(FString::Format("-Scene={}", Arena));
    CHECK(ById.StartupScene == Arena);
    CHECK(ById.StartupSceneName.IsEmpty());

    // A name waits for the assets; until then the project's scene stays
    FApplicationDesc ByName = Apply("-Scene=Arena");
    CHECK(ByName.StartupScene == Project);
    CHECK(ByName.StartupSceneName == "Arena");
    FApplicationCommandLine::ResolveStartupScene(ByName, *Assets.GetValue());
    CHECK(ByName.StartupScene == Arena);
    CHECK(ByName.StartupSceneName.IsEmpty());

    // A name that finds no scene keeps the project's
    FApplicationDesc Missing = Apply("-Scene=Nope");
    FApplicationCommandLine::ResolveStartupScene(Missing, *Assets.GetValue());
    CHECK(Missing.StartupScene == Project);
    CHECK(Missing.StartupSceneName.IsEmpty());
    (void)FFileSystem::DeleteDirectoryRecursively(Content);
}

TEST_CASE("-Verbose asks the setting log.Level for every message")
{
    const char* const Arguments[] = {"Game", "-Verbose"};
    FApplicationDesc Desc;
    REQUIRE(FApplicationCommandLine::Apply(Desc, MCommandLine::Parse(2, Arguments)).IsOk());
    const TOptional<FString> Level = Desc.CommandLine.GetValue(FLogSettings::LevelName);
    REQUIRE(Level.IsSet());
    CHECK(Level.GetValue() == "Verbose");
}
