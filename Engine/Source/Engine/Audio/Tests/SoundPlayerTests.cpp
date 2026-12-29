#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Audio/Subsystems/SAudioSubsystem.h"
#include "Audio/Subsystems/SSoundPlayerSubsystem.h"
#include "Audio/Types/FAudioAssetTypes.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Core/Logging/Libraries/LLogLibrary.h"
#include "Core/Misc/Libraries/LSystemLibrary.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Core/Modules/Registries/MKindRegistry.h"
#include "Core/Modules/Types/FTestRegistries.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "FLongOggFile.h"
#include "World/Actions/Types/FAction.h"
#include "World/Objects/MSession.h"

#include <doctest/doctest.h>

#if !ENGINE_BUILD_SHIPPING
// Counts the warnings that sounds give while it lives
class FSoundWarnings final : public ILogListener
{
public: // Functions
    FSoundWarnings() { LLogLibrary::AddListener(*this); }
    ~FSoundWarnings() override { LLogLibrary::RemoveListener(*this); }

    //~ Begin ILogListener
    void OnLogLine(const FLogLine& Line) override
    {
        Count += Line.Level == ELogLevel::Warning && (Line.Category == "Sounds" || Line.Category == "Audio") ? 1 : 0;
    }
    //~ End ILogListener

public: // Variables
    /** How many there were */
    int32 Count = 0;
};

TEST_CASE("A world sound follows reloads and retries a repaired file")
{
    const FString Directory = LPathLibrary::Combine(LFileSystemLibrary::GetTempDirectory(), FString::Format("MoonSoundTest-{}", FGuid::NewGuid()));
    REQUIRE(LFileSystemLibrary::CreateDirectories(Directory).IsOk());
    struct FCleanup final
    {
        FString Path;
        ~FCleanup() { (void)LFileSystemLibrary::DeleteDirectoryRecursively(Path); }
    } Cleanup{Directory};

    // One silent 16-bit mono sample at 8 kHz.
    static constexpr uint8 Wav[] = {
        'R', 'I', 'F', 'F', 38, 0, 0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ',
        16, 0, 0, 0, 1, 0, 1, 0, 64, 31, 0, 0, 128, 62, 0, 0, 2, 0, 16, 0,
        'd', 'a', 't', 'a', 2, 0, 0, 0, 0, 0,
    };
    static constexpr uint8 Broken[] = {'b', 'r', 'o', 'k', 'e', 'n'};
    const FString SoundFile = LPathLibrary::Combine(Directory, "Sound.asset");
    FAssetMeta Meta;
    Meta.Id = FAssetId::New();
    Meta.Type = "Sound";
    const FAssetId Id = Meta.Id;
    const FString WavData = FString(reinterpret_cast<const char*>(Wav), static_cast<int32>(sizeof(Wav)));
    REQUIRE(LAssetFileLibrary::Save(SoundFile, Meta, WavData).IsOk());

    MAssetTypeRegistry Types;
    FAudioAssetTypes::Register(Types);
    TResult<TUniquePtr<MAssetRegistry>> Created = MAssetRegistry::Create(Directory, Types);
    REQUIRE(Created.IsOk());
    TUniquePtr<MAssetRegistry> Assets = Created.StealValue();
    Assets->WatchFiles();
    MJobSystem Jobs(1);
    MSession Session;
    Session.Seed(*Assets);
    Session.Seed(Jobs);
    SAudioSubsystem Audio;
    Audio.Initialize(Session);
    Session.Seed(Audio);
    SSoundPlayerSubsystem Player;
    Player.Initialize(Session);
    FSoundCue Cue;
    Cue.Sound.Id = Id;

    const FSoundHandle First = Player.Play(Cue);
    REQUIRE(First.IsValid());
    TResult<TSharedPtr<ASoundAsset>> Loaded = Audio.LoadSound(*Assets, Id);
    REQUIRE(Loaded.IsOk());
    TWeakPtr<ASoundAsset> Retained(Loaded.GetValue());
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
            LSystemLibrary::Sleep(0.05);
        }
        return false;
    };

    // A sound that fails says so once, however often it is asked for
    FSoundWarnings Warnings;
    FSoundHandle Loop;
    REQUIRE(LAssetFileLibrary::SaveData(SoundFile, FString(reinterpret_cast<const char*>(Broken), static_cast<int32>(sizeof(Broken)))).IsOk());
    REQUIRE(Changed());
    CHECK_FALSE(Player.Play(Cue).IsValid());
    for (int32 Frame = 0; Frame < 3; ++Frame)
    {
        Player.SetLooping(Loop, Cue, true);
    }
    CHECK_FALSE(Loop.IsValid());
    CHECK(Warnings.Count == 1);
    REQUIRE(LAssetFileLibrary::SaveData(SoundFile, WavData).IsOk());
    REQUIRE(Changed());
    CHECK(Player.Play(Cue).IsValid());

    // A long file that a worker finds damaged ends its loop, which does not start again; the test holds the sound meanwhile
    const FLongOggFile Damaged(true);
    const TResult<TArray<uint8>> OggData = LFileSystemLibrary::ReadBinaryFile(Damaged.Path);
    REQUIRE(OggData.IsOk());
    REQUIRE(LAssetFileLibrary::SaveData(SoundFile, FString(reinterpret_cast<const char*>(OggData->GetData()), OggData->Num())).IsOk());
    REQUIRE(Changed());
    Player.SetLooping(Loop, Cue, true);
    Loaded = Audio.LoadSound(*Assets, Id);
    if (Loaded.IsOk())
    {
        (void)Loaded.GetValue()->GetPeaks(1);
    }
    Audio.OnFrame(0.0f);
    CHECK_FALSE(Audio.IsPlaying(Loop));
    Player.SetLooping(Loop, Cue, true);
    const int32 Said = Warnings.Count;
    Player.SetLooping(Loop, Cue, true);
    CHECK_FALSE(Player.IsPlaying(Loop));
    CHECK(Warnings.Count == Said);
    REQUIRE(LAssetFileLibrary::SaveData(SoundFile, WavData).IsOk());
    REQUIRE(Changed());
    CHECK(Player.Play(Cue).IsValid());

    REQUIRE(LFileSystemLibrary::DeleteFile(SoundFile).IsOk());
    REQUIRE(Changed());
    CHECK_FALSE(Player.Play(Cue).IsValid());
    REQUIRE(LAssetFileLibrary::Save(SoundFile, Meta, WavData).IsOk());
    REQUIRE(Changed());
    CHECK(Player.Play(Cue).IsValid());

    // The build makes it an action, so flows and animations can play one, as it does with those of the World module
    CHECK(FTestRegistries::GetLinked().GetRegistry<MKindRegistry>().GetStructs().Num() > 0);
    const FKindInfo& Actions = LReflectionLibrary::GetKind<FAction>();
    CHECK(Actions.Find("PlaySoundAction") != nullptr);
    CHECK(Actions.Find("SwitchAction") != nullptr);
}
#endif
