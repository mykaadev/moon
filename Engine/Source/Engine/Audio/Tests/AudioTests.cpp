#include "Audio/Assets/ASoundAsset.h"
#include "Audio/Objects/MPannedStream.h"
#include "Audio/Subsystems/SAudioSubsystem.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Core/Misc/Libraries/LSystemLibrary.h"
#include "FLongOggFile.h"
#include "World/Objects/MSession.h"

#include <SDL3/SDL_hints.h>
#include <doctest/doctest.h>

// Makes the sounds these tests play; the audio has no device, so only Update moves the time
struct FAudioTest final
{
    /** One second of 16-bit stereo at 1 kHz: the first half loud on the left, then silence */
    [[nodiscard]] static TSharedPtr<ASoundAsset> MakeSound()
    {
        static constexpr int32 Frames = 1000;
        TArray<uint8> Wav = {
            'R', 'I', 'F', 'F', 0xC4, 0x0F, 0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ',
            16, 0, 0, 0, 1, 0, 2, 0, 0xE8, 3, 0, 0, 0xA0, 0x0F, 0, 0, 4, 0, 16, 0,
            'd', 'a', 't', 'a', 0xA0, 0x0F, 0, 0,
        };
        for (int32 Frame = 0; Frame < Frames; ++Frame)
        {
            const bool bLoud = Frame < Frames / 2;
            Wav.Append({0, static_cast<uint8>(bLoud ? 0x40 : 0), 0, 0});
        }
        const FString Path = LPathLibrary::Combine(LFileSystemLibrary::GetTempDirectory(), FString::Format("MoonAudioTest-{}.wav", FGuid::NewGuid()));
        REQUIRE(LFileSystemLibrary::WriteBinaryFile(Path, Wav).IsOk());
        TResult<TUniquePtr<ASoundAsset>> Loaded = ASoundAsset::Load(Path);
        (void)LFileSystemLibrary::DeleteFile(Path);
        REQUIRE(Loaded.IsOk());
        return TSharedPtr<ASoundAsset>(Loaded.StealValue());
    }
};

TEST_CASE("A sound goes on from where it is sought")
{
    SAudioSubsystem Audio;
    const FSoundHandle Handle = Audio.Play(FAudioTest::MakeSound());
    Audio.Update(0.25f);
    CHECK(Audio.GetTime(Handle).Get(0.0f) == doctest::Approx(0.25f));
    Audio.Seek(Handle, 0.75f);
    CHECK(Audio.GetTime(Handle).Get(0.0f) == doctest::Approx(0.75f));
    Audio.Update(0.2f);
    CHECK(Audio.IsPlaying(Handle));
    Audio.Update(0.1f);
    CHECK_FALSE(Audio.IsPlaying(Handle));
    CHECK_FALSE(Audio.GetTime(Handle).IsSet());
}

TEST_CASE("A loop counts its time from its start each round, and ends after the loop is turned off")
{
    SAudioSubsystem Audio;
    const FSoundHandle Handle = Audio.Play(FAudioTest::MakeSound());
    Audio.SetLoop(Handle, true);
    Audio.Update(2.25f);
    CHECK(Audio.GetTime(Handle).Get(0.0f) == doctest::Approx(0.25f));
    Audio.SetLoop(Handle, false);
    Audio.Update(0.5f);
    CHECK(Audio.IsPlaying(Handle));
    Audio.Update(0.5f);
    CHECK_FALSE(Audio.IsPlaying(Handle));
}

TEST_CASE("The list of playing sounds has every volume and mute in it")
{
    SAudioSubsystem Audio;
    FSoundParams Params;
    Params.Volume = 0.5f;
    Params.Bus = "Music";
    (void)Audio.Play(FAudioTest::MakeSound(), Params);
    Audio.SetBusVolume("Music", 0.5f);
    REQUIRE(Audio.GetPlaying().Num() == 1);
    const FPlayingSound Loud = Audio.GetPlaying()[0];
    CHECK(Loud.Bus == "Music");
    CHECK(Loud.Volume == doctest::Approx(0.25f));
    CHECK(Loud.Level.X == doctest::Approx(0.125f));
    CHECK(Loud.Level.Y == doctest::Approx(0.0f));
    CHECK_FALSE(Loud.Distance.IsSet());

    // Mute leaves the volume as it was
    Audio.SetBusMuted("Music", true);
    CHECK(Audio.GetPlaying()[0].Volume == 0.0f);
    CHECK(Audio.GetPlaying()[0].Level.X == 0.0f);
    CHECK(Audio.GetBusVolume("Music") == doctest::Approx(0.5f));
    Audio.SetBusMuted("Music", false);
    Audio.SetMuted(true);
    CHECK(Audio.GetPlaying()[0].Volume == 0.0f);
    Audio.SetMuted(false);
    Audio.Update(0.6f);
    CHECK(Audio.GetPlaying()[0].Volume == doctest::Approx(0.25f));
    CHECK(Audio.GetPlaying()[0].Level.X == 0.0f);
}

TEST_CASE("A placed sound says how far it is and on which side")
{
    SAudioSubsystem Audio;
    FSoundParams Params;
    Params.Position = FVector2(800.0f, 0.0f);
    (void)Audio.Play(FAudioTest::MakeSound(), Params);
    const FPlayingSound Sound = Audio.GetPlaying()[0];
    CHECK(Sound.Distance.Get(0.0f) == doctest::Approx(800.0f));
    CHECK(Sound.Pan.Get(0.0f) == doctest::Approx(0.5f));
}

TEST_CASE("Samples that wait to play change sides with their sound")
{
    // Eight samples of both speakers at full height wait before the side is set; no device is needed to take them
    SDL_AudioSpec Stereo;
    Stereo.format = SDL_AUDIO_F32;
    Stereo.channels = 2;
    Stereo.freq = 48000;
    SDL_AudioStream* const Source = SDL_CreateAudioStream(&Stereo, &Stereo);
    REQUIRE(Source != nullptr);
    float Waiting[16];
    for (float& Sample : Waiting)
    {
        Sample = 1.0f;
    }
    REQUIRE(SDL_PutAudioStreamData(Source, Waiting, sizeof(Waiting)));
    TUniquePtr<MPannedStream> Panned = MPannedStream::Create(*Source, Stereo);
    REQUIRE(Panned.IsValid());

    // Half of them play on the right, and the other half on the left
    float Played[8];
    Panned->SetPan(1.0f);
    REQUIRE(SDL_GetAudioStreamData(Panned->GetStream(), Played, sizeof(Played)) == static_cast<int>(sizeof(Played)));
    CHECK(Played[6] == doctest::Approx(0.0f));
    CHECK(Played[7] == doctest::Approx(1.0f));
    Panned->SetPan(-1.0f);
    REQUIRE(SDL_GetAudioStreamData(Panned->GetStream(), Played, sizeof(Played)) == static_cast<int>(sizeof(Played)));
    CHECK(Played[0] == doctest::Approx(1.0f));
    CHECK(Played[1] == doctest::Approx(0.0f));
    Panned.Reset();
    SDL_DestroyAudioStream(Source);
}

// A job system whose only worker is busy until it is let go, so what else it gets to do waits
struct FBusyWorker final
{
    /** Gives the worker its work */
    FBusyWorker()
        : Work(Jobs.Start(1, 1, [this](int32, int32, int32)
          {
              while (bBusy.Load())
              {
                  LSystemLibrary::YieldThread();
              }
          }))
    {
    }

    /** Lets the worker go */
    ~FBusyWorker() { bBusy.Store(false); }

    /** True until the worker may go on */
    TAtomic<bool> bBusy = true;

    /** The worker; it goes before bBusy, once its jobs are done */
    MJobSystem Jobs = MJobSystem(1);

    /** What keeps the worker busy */
    FJobHandle Work;
};

TEST_CASE("A long Ogg file is there at once, and plays from its start once it is decoded")
{
    const FLongOggFile File;
    TResult<TUniquePtr<ASoundAsset>> Now = ASoundAsset::Load(File.Path);
    REQUIRE(Now.IsOk());
    FBusyWorker Worker;
    TResult<TUniquePtr<ASoundAsset>> Later = ASoundAsset::Load(File.Path, &Worker.Jobs);
    REQUIRE(Later.IsOk());
    const TSharedPtr<ASoundAsset> Sound(Later.StealValue());
    CHECK(Sound->GetDuration() == doctest::Approx(FLongOggFile::Duration));
    CHECK(Sound->GetChannels() == 1);
    CHECK(Sound->GetSampleRate() == 8000);

    // Three wait for the samples: one goes on from its middle, one is held, and one is stopped before they come
    SAudioSubsystem Audio;
    const FSoundHandle Whole = Audio.Play(Sound);
    const FSoundHandle Half = Audio.Play(Sound);
    const FSoundHandle Held = Audio.Play(Sound);
    const FSoundHandle Stopped = Audio.Play(Sound);
    Audio.Seek(Half, 0.128f);
    Audio.SetPaused(Held, true);
    Audio.Update(10.0f);
    Audio.Stop(Stopped);
    CHECK(Audio.GetPlayingCount() == 3);
    CHECK(Audio.GetTime(Whole).Get(1.0f) == 0.0f);
    CHECK(Audio.GetPlaying()[0].Level.X == 0.0f);

    // Whoever needs the samples now waits for them, and they are the same
    const TArray<float> Peaks = Sound->GetPeaks(8);
    CHECK(Peaks == Now.GetValue()->GetPeaks(8));
    CHECK(Peaks[0] > 0.1f);
    CHECK(Sound->GetDuration() == Now.GetValue()->GetDuration());
    CHECK(Sound->GetLevel(0.1f).X == Now.GetValue()->GetLevel(0.1f).X);
    Audio.Update(0.1f);
    CHECK(Audio.GetTime(Whole).Get(0.0f) == doctest::Approx(0.1f));
    CHECK(Audio.GetTime(Half).Get(0.0f) == doctest::Approx(0.228f));
    CHECK(Audio.GetTime(Held).Get(1.0f) == 0.0f);
    Audio.SetPaused(Held, false);
    Audio.Update(0.1f);
    CHECK(Audio.IsPlaying(Whole));
    CHECK_FALSE(Audio.IsPlaying(Half));
    CHECK(Audio.GetTime(Held).Get(0.0f) == doctest::Approx(0.1f));
    Audio.Update(0.1f);
    CHECK_FALSE(Audio.IsPlaying(Whole));
}

TEST_CASE("A long Ogg file that turns out to be damaged ends, and does not play again")
{
    const FLongOggFile File(true);
    CHECK(ASoundAsset::Load(File.Path).IsError());
    FBusyWorker Worker;
    TResult<TUniquePtr<ASoundAsset>> Later = ASoundAsset::Load(File.Path, &Worker.Jobs);
    REQUIRE(Later.IsOk());
    const TSharedPtr<ASoundAsset> Sound(Later.StealValue());
    SAudioSubsystem Audio;
    FSoundParams Params;
    Params.bLoop = true;
    const FSoundHandle Handle = Audio.Play(Sound, Params);
    CHECK(Audio.IsPlaying(Handle));
    CHECK(Sound->GetPeaks(1)[0] == 0.0f);
    Audio.Update(0.1f);
    CHECK_FALSE(Audio.IsPlaying(Handle));
    CHECK_FALSE(Audio.Play(Sound, Params).IsValid());
}

TEST_CASE("A long Ogg file is heard to its end on the device")
{
    const FLongOggFile File;
    SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
    MSession Session;
    SAudioSubsystem Audio;
    Audio.Initialize(Session);
    SDL_ResetHint(SDL_HINT_AUDIO_DRIVER);
    REQUIRE(Audio.HasDevice());
    FBusyWorker Worker;
    TResult<TUniquePtr<ASoundAsset>> Later = ASoundAsset::Load(File.Path, &Worker.Jobs);
    REQUIRE(Later.IsOk());
    const TSharedPtr<ASoundAsset> Sound(Later.StealValue());
    const FSoundHandle Handle = Audio.Play(Sound);
    Audio.Update(0.0f);
    CHECK(Audio.IsPlaying(Handle));
    (void)Sound->GetPeaks(1);
    Audio.Update(0.0f);
    CHECK(Audio.IsPlaying(Handle));
    for (int32 Attempt = 0; Attempt < 100 && Audio.IsPlaying(Handle); ++Attempt)
    {
        LSystemLibrary::Sleep(0.05);
        Audio.Update(0.0f);
    }
    CHECK_FALSE(Audio.IsPlaying(Handle));
}

TEST_CASE("A sound may go while a worker still decodes it")
{
    const FLongOggFile File;
    FBusyWorker Worker;
    TResult<TUniquePtr<ASoundAsset>> Later = ASoundAsset::Load(File.Path, &Worker.Jobs);
    REQUIRE(Later.IsOk());
    Later.StealValue().Reset();
}

TEST_CASE("Held sounds wait on the device and go on afterwards")
{
    // SDL's dummy device takes the samples as fast as speakers do, and nobody hears them
    SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
    MSession Session;
    SAudioSubsystem Audio;
    Audio.Initialize(Session);
    SDL_ResetHint(SDL_HINT_AUDIO_DRIVER);
    REQUIRE(Audio.HasDevice());

    // The last tenth of a second is still there after three times as long
    Audio.SetHeld(true);
    const FSoundHandle Handle = Audio.Play(FAudioTest::MakeSound());
    Audio.Seek(Handle, 0.9f);
    LSystemLibrary::Sleep(0.3);
    Audio.Update(0.0f);
    CHECK(Audio.IsPlaying(Handle));

    Audio.SetHeld(false);
    for (int32 Attempt = 0; Attempt < 100 && Audio.IsPlaying(Handle); ++Attempt)
    {
        LSystemLibrary::Sleep(0.05);
        Audio.Update(0.0f);
    }
    CHECK_FALSE(Audio.IsPlaying(Handle));
}
