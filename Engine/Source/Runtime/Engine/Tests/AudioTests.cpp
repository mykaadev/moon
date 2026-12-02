#include "Audio/MAudio.h"
#include "Audio/MSound.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"

#include <doctest/doctest.h>

#include <chrono>
#include <thread>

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

// Updates Audio about every 10 ms of real time, until Handle stops or a second passes
static void WaitUntilStopped(MAudio& Audio, FSoundHandle Handle)
{
    for (int32 Frame = 0; Frame < 100 && Audio.IsPlaying(Handle); ++Frame)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        Audio.Update(0.01f);
    }
}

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
    const TUniquePtr<MAudio> Audio = MAudio::Create();

    const FSoundHandle Once = Audio->Play(Sound, {.Volume = 0.5f});
    const FSoundHandle Loop = Audio->Play(Sound, {.bLoop = true});
    CHECK(Once.IsValid());
    CHECK(Audio->IsPlaying(Once));
    CHECK(Audio->GetPlayingCount() == 2);

    // The short sound ends on its own; the loop goes on after many of its lengths
    WaitUntilStopped(*Audio, Once);
    CHECK_FALSE(Audio->IsPlaying(Once));
    for (int32 Frame = 0; Frame < 10; ++Frame)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        Audio->Update(0.01f);
    }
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
