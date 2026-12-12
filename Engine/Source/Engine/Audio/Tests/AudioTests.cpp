#include "Audio/Data/FAudioSettings.h"
#include "Audio/Library/FAudioSpace.h"
#include "Audio/MAudio.h"
#include "Audio/MSound.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Misc/Library/FSystem.h"
#include "Reflection/Library/FReflection.h"
#include "Reflection/PropertyMarkers.h"
#include "Settings/MSettings.h"
#include "World/MSession.h"

#include <doctest/doctest.h>

// A silent .wav file of Seconds, 16-bit mono at 44100 samples a second, in the temporary folder.
// Silence, so a test on a computer with speakers makes no sound
class FTestSoundFile final
{
public: // Functions
    /** Writes the file */
    explicit FTestSoundFile(float Seconds)
    {
        const uint32 SampleRate = 44100;
        const uint32 DataBytes = static_cast<uint32>(Seconds * static_cast<float>(SampleRate)) * 2;
        TArray<uint8> Bytes;
        const auto Text = [&Bytes](const char* Characters)
        {
            for (int32 Index = 0; Index < 4; ++Index)
            {
                Bytes.Add(static_cast<uint8>(Characters[Index]));
            }
        };
        const auto Number = [&Bytes](uint32 Value, int32 Size)
        {
            for (int32 Index = 0; Index < Size; ++Index)
            {
                Bytes.Add(static_cast<uint8>(Value >> (8 * Index)));
            }
        };
        Text("RIFF");
        Number(36 + DataBytes, 4);
        Text("WAVE");
        Text("fmt ");
        Number(16, 4);
        Number(1, 2); // plain samples
        Number(1, 2); // one channel
        Number(SampleRate, 4);
        Number(SampleRate * 2, 4);
        Number(2, 2);
        Number(16, 2);
        Text("data");
        Number(DataBytes, 4);
        for (uint32 Index = 0; Index < DataBytes; ++Index)
        {
            Bytes.Add(0);
        }
        REQUIRE(FFileSystem::WriteBinaryFile(Path, Bytes).IsOk());
    }

    /** Deletes the file */
    ~FTestSoundFile() { (void)FFileSystem::DeleteFile(Path); }

    FTestSoundFile(const FTestSoundFile&) = delete;
    FTestSoundFile& operator=(const FTestSoundFile&) = delete;

public: // Variables
    /** Where the file is */
    FString Path = FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("EngineTests-{}.wav", FGuid::NewGuid()));
};

// Runs an audio device in real time for the tests
class FAudioTest final
{
public: // Functions
    /** An audio that opened the default device, as a session starts it; it plays silently without one */
    [[nodiscard]] static TUniquePtr<MAudio> Open()
    {
        MSession Session;
        TUniquePtr<MAudio> Audio = MakeUnique<MAudio>();
        Audio->Initialize(Session);
        return Audio;
    }

    /** Updates Audio Count times, about every 10 ms of real time */
    static void RunFrames(MAudio& Audio, int32 Count)
    {
        for (int32 Frame = 0; Frame < Count; ++Frame)
        {
            FSystem::Sleep(0.01);
            Audio.Update(0.01f);
        }
    }

    /** Updates Audio about every 10 ms of real time, until Handle stops or a second passes */
    static void WaitUntilStopped(MAudio& Audio, FSoundHandle Handle)
    {
        for (int32 Frame = 0; Frame < 100 && Audio.IsPlaying(Handle); ++Frame)
        {
            RunFrames(Audio, 1);
        }
    }
};

TEST_CASE("A sound reads its length from its .wav file, and a missing or broken file is an error")
{
    const FTestSoundFile File(0.25f);
    const TResult<TUniquePtr<MSound>> Sound = MSound::Load(File.Path);
    REQUIRE(Sound.IsOk());
    CHECK((*Sound)->GetDuration() == doctest::Approx(0.25f).epsilon(0.001));

    CHECK(MSound::Load(FPath::Combine(FFileSystem::GetTempDirectory(), "EngineTests-missing.wav")).IsError());
    const FString Broken = FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("EngineTests-{}.wav", FGuid::NewGuid()));
    REQUIRE(FFileSystem::WriteTextFile(Broken, "not a sound").IsOk());
    CHECK(MSound::Load(Broken).GetError().Message.Contains("cannot be read"));
    (void)FFileSystem::DeleteFile(Broken);
}

TEST_CASE("A sound plays to its end, a loop plays until it is stopped, with or without an audio device")
{
    const FTestSoundFile File(0.03f);
    const TSharedPtr<MSound> Sound(MSound::Load(File.Path).StealValue());
    const TUniquePtr<MAudio> Audio = FAudioTest::Open();

    const FSoundHandle Once = Audio->Play(Sound, {.Volume = 0.5f});
    const FSoundHandle Loop = Audio->Play(Sound, {.bLoop = true});
    CHECK(Once.IsValid());
    CHECK(Audio->IsPlaying(Once));
    CHECK(Audio->GetPlayingCount() == 2);

    // The short sound ends on its own; the loop goes on after many of its lengths
    FAudioTest::WaitUntilStopped(*Audio, Once);
    CHECK_FALSE(Audio->IsPlaying(Once));
    FAudioTest::RunFrames(*Audio, 10);
    CHECK(Audio->IsPlaying(Loop));

    Audio->Stop(Loop);
    CHECK_FALSE(Audio->IsPlaying(Loop));
    CHECK(Audio->GetPlayingCount() == 0);

    // Stopping a sound that ended, or a handle of nothing, does nothing
    Audio->Stop(Once);
    CHECK_FALSE(Audio->Play(TSharedPtr<MSound>()).IsValid());
    Audio->SetMasterVolume(2.0f);
    CHECK(Audio->GetMasterVolume() == 1.0f);
}

// A fifth of a second of a 440 Hz tone, Ogg Vorbis, mono at 22050 samples a second, made with ffmpeg
static constexpr unsigned char ToneOgg[] = {
#embed "Data/Tone.ogg"
};

TEST_CASE("An Ogg Vorbis sound decodes to its length, and a broken one is an error")
{
    const FString Path = FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("EngineTests-{}.ogg", FGuid::NewGuid()));
    REQUIRE(FFileSystem::WriteBinaryFile(Path, TArrayView<const uint8>(ToneOgg, static_cast<int32>(sizeof(ToneOgg)))).IsOk());
    const TResult<TUniquePtr<MSound>> Sound = MSound::Load(Path);
    REQUIRE(Sound.IsOk());
    CHECK(Sound.GetValue()->GetDuration() == doctest::Approx(0.2f).epsilon(0.05));
    const uint8 Broken[] = {'O', 'g', 'g', 'S', 0, 1, 2, 3};
    REQUIRE(FFileSystem::WriteBinaryFile(Path, Broken).IsOk());
    CHECK(MSound::Load(Path).GetError().Message.Contains("not an Ogg Vorbis file"));
    (void)FFileSystem::DeleteFile(Path);
}

TEST_CASE("A placed sound fades with distance and pans to its side, keeping its loudness")
{
    const FAudioHearing Hearing{.Near = 100.0f, .Far = 1100.0f, .PanWidth = 500.0f};
    CHECK(FAudioSpace::GetAttenuation({0.0f, 0.0f}, {50.0f, 0.0f}, Hearing) == 1.0f);
    CHECK(FAudioSpace::GetAttenuation({0.0f, 0.0f}, {600.0f, 0.0f}, Hearing) == doctest::Approx(0.25f));
    CHECK(FAudioSpace::GetAttenuation({0.0f, 0.0f}, {0.0f, 2000.0f}, Hearing) == 0.0f);
    CHECK(FAudioSpace::GetPan({0.0f, 0.0f}, {-250.0f, 0.0f}, Hearing) == doctest::Approx(-0.5f));
    CHECK(FAudioSpace::GetPan({0.0f, 0.0f}, {900.0f, 0.0f}, Hearing) == 1.0f);
    float Left = 0.0f;
    float Right = 0.0f;
    FAudioSpace::GetSpeakerGains(0.0f, Left, Right);
    CHECK(Left == doctest::Approx(Right));
    CHECK(Left * Left + Right * Right == doctest::Approx(1.0f));
    FAudioSpace::GetSpeakerGains(1.0f, Left, Right);
    CHECK(Left == doctest::Approx(0.0f).epsilon(0.001));
    CHECK(Right == doctest::Approx(1.0f));
}

TEST_CASE("A sound follows its bus's volume, and a placed sound plays without a device too")
{
    const TUniquePtr<MAudio> Audio = FAudioTest::Open();
    REQUIRE(Audio.IsValid());
    CHECK(Audio->GetBusVolume("Music") == 1.0f);
    Audio->SetBusVolume("Music", 0.25f);
    CHECK(Audio->GetBusVolume("Music") == 0.25f);
    Audio->SetBusVolume("Music", 3.0f);
    CHECK(Audio->GetBusVolume("Music") == 1.0f);

    const FTestSoundFile File(0.1f);
    const TSharedPtr<MSound> Sound(MSound::Load(File.Path).StealValue());
    Audio->SetListener({0.0f, 0.0f});
    const FSoundHandle Placed = Audio->Play(Sound, {.Volume = 1.0f, .Bus = "Effects", .Position = FVector2{300.0f, 0.0f}});
    CHECK(Audio->IsPlaying(Placed));
    Audio->SetPosition(Placed, {-300.0f, 0.0f});
    FAudioTest::WaitUntilStopped(*Audio, Placed);
    CHECK_FALSE(Audio->IsPlaying(Placed));
}

TEST_CASE("A saved audio.Volume plays from the first frame, and a changed bus volume applies at once")
{
    const FString File = FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("EngineTests-{}.toml", FGuid::NewGuid()));
    REQUIRE(FFileSystem::WriteTextFile(File, "[audio]\nVolume = 0.3\n").IsOk());
    MSettings Settings;
    REQUIRE(Settings.LoadFile(ESettingLayer::User, File).IsOk());
    (void)FFileSystem::DeleteFile(File);
    static_cast<void>(Settings.Register<FAudioSettings>({.Prefix = "audio", .Section = "Audio"}));

    MSession Session;
    Session.Seed(Settings);
    const MAudio& Audio = Session.AddSubsystem<MAudio>(EFramePhase::AfterWorld);
    Session.Start();
    CHECK(Audio.GetMasterVolume() == doctest::Approx(0.3f));
    CHECK(Audio.GetBusVolume("Music") == 1.0f);

    REQUIRE(Settings.SetValue("audio.MusicVolume", "0.5", ESettingLayer::Console).IsOk());
    CHECK(Audio.GetBusVolume("Music") == 0.5f);
    Session.Stop();
}

TEST_CASE("A held sound waits where it is, and goes on to its end when let go")
{
    const FTestSoundFile File(0.03f);
    const TSharedPtr<MSound> Sound(MSound::Load(File.Path).StealValue());
    const TUniquePtr<MAudio> Audio = FAudioTest::Open();

    const FSoundHandle Once = Audio->Play(Sound);
    Audio->SetPaused(Once, true);
    FAudioTest::RunFrames(*Audio, 10);
    CHECK(Audio->IsPlaying(Once));

    Audio->SetPaused(Once, false);
    FAudioTest::WaitUntilStopped(*Audio, Once);
    CHECK_FALSE(Audio->IsPlaying(Once));
}

// A behavior's sound, as a reference
struct FAudioTestSounds final
{
    /** The sound */
    MPROPERTY(EditAnywhere)
    TAssetRef<MSound> Hit{};
};

TEST_CASE("A sound reference is saved as its asset id, and offers only sounds")
{
    const FStructInfo& Info = FReflection::GetStruct<FAudioTestSounds>();
    REQUIRE(Info.Properties.Num() == 1);
    const FPropertyInfo& Hit = Info.Properties[0];
    CHECK(Hit.Kind == EPropertyKind::AssetId);
    CHECK(Hit.AssetType == "Sound");

    FAudioTestSounds Sounds;
    Sounds.Hit.Id = FAssetId::New();
    const FString Text = Hit.ToText(&Sounds.Hit);
    CHECK(Text == Sounds.Hit.Id.ToString());
    FAudioTestSounds Read;
    REQUIRE(Hit.FromText(&Read.Hit, Text));
    CHECK(Read.Hit == Sounds.Hit);
    CHECK(static_cast<const void*>(&Read.Hit.Id) == static_cast<const void*>(&Read.Hit));
}
