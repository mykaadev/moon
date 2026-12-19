#include "Assets/Library/FAssetFile.h"
#include "Assets/MAssetRegistry.h"
#include "Assets/MAssetTypes.h"
#include "Audio/FAudioAssetTypes.h"
#include "Audio/MAudio.h"
#include "Audio/MSoundPlayer.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Misc/Library/FSystem.h"
#include "World/MSession.h"

#include <doctest/doctest.h>

#if !ENGINE_BUILD_SHIPPING
TEST_CASE("A world sound follows reloads and retries a repaired file")
{
    const FString Directory = FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("MoonSoundTest-{}", FGuid::NewGuid()));
    REQUIRE(FFileSystem::CreateDirectories(Directory).IsOk());
    struct FCleanup final
    {
        FString Path;
        ~FCleanup() { (void)FFileSystem::DeleteDirectoryRecursively(Path); }
    } Cleanup{Directory};

    // One silent 16-bit mono sample at 8 kHz.
    static constexpr uint8 Wav[] = {
        'R', 'I', 'F', 'F', 38, 0, 0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ',
        16, 0, 0, 0, 1, 0, 1, 0, 64, 31, 0, 0, 128, 62, 0, 0, 2, 0, 16, 0,
        'd', 'a', 't', 'a', 2, 0, 0, 0, 0, 0,
    };
    static constexpr uint8 Broken[] = {'b', 'r', 'o', 'k', 'e', 'n'};
    const FString SoundFile = FPath::Combine(Directory, "Sound.asset");
    FAssetMeta Meta;
    Meta.Id = FAssetId::New();
    Meta.Type = "Sound";
    const FAssetId Id = Meta.Id;
    const FString WavData = FString(reinterpret_cast<const char*>(Wav), static_cast<int32>(sizeof(Wav)));
    REQUIRE(FAssetFile::Save(SoundFile, Meta, WavData).IsOk());

    MAssetTypes Types;
    FAudioAssetTypes::Register(Types);
    TResult<TUniquePtr<MAssetRegistry>> Created = MAssetRegistry::Create(Directory, Types);
    REQUIRE(Created.IsOk());
    TUniquePtr<MAssetRegistry> Assets = Created.StealValue();
    Assets->WatchFiles();
    MSession Session;
    Session.Seed(*Assets);
    MAudio Audio;
    Audio.Initialize(Session);
    Session.Seed(Audio);
    MSoundPlayer Player;
    Player.Initialize(Session);
    FSoundCue Cue;
    Cue.Sound.Id = Id;

    const FSoundHandle First = Player.Play(Cue);
    REQUIRE(First.IsValid());
    TResult<TSharedPtr<MSound>> Loaded = Audio.LoadSound(*Assets, Id);
    REQUIRE(Loaded.IsOk());
    TWeakPtr<MSound> Retained(Loaded.GetValue());
    Player.Stop(First);
    Loaded = MakeError("Released by the test");
    CHECK(Retained.Pin().IsValid());

    const auto Changed = [&]()
    {
        for (int32 Attempt = 0; Attempt < 100; ++Attempt)
        {
            Assets->PollChanges();
            if (Assets->GetChangedAssets().Contains(Id))
            {
                Audio.OnFrame(0.0f);
                return true;
            }
            FSystem::Sleep(0.05);
        }
        return false;
    };

    REQUIRE(FAssetFile::SaveData(SoundFile, FString(reinterpret_cast<const char*>(Broken), static_cast<int32>(sizeof(Broken)))).IsOk());
    REQUIRE(Changed());
    CHECK_FALSE(Player.Play(Cue).IsValid());
    REQUIRE(FAssetFile::SaveData(SoundFile, WavData).IsOk());
    REQUIRE(Changed());
    CHECK(Player.Play(Cue).IsValid());

    REQUIRE(FFileSystem::DeleteFile(SoundFile).IsOk());
    REQUIRE(Changed());
    CHECK_FALSE(Player.Play(Cue).IsValid());
    REQUIRE(FAssetFile::Save(SoundFile, Meta, WavData).IsOk());
    REQUIRE(Changed());
    CHECK(Player.Play(Cue).IsValid());
}
#endif
