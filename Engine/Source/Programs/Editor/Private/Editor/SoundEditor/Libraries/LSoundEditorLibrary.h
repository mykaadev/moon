#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/SoundEditor/Types/FSoundEditorData.h"

// The library of a sound's tab: hears the sound and shows its wave
class LSoundEditorLibrary final
{
public: // Functions
    LSoundEditorLibrary() = delete;

    /** Plays the sound from where it stands, stopping it first if it plays */
    [[nodiscard]] static TResult<FString> Play(FSoundEditorData& Data, class MEditor& Editor);

    /** Stops the sound; the next Play starts at its beginning */
    static void Stop(FSoundEditorData& Data, class MEditor& Editor);

    /** Goes to Time of the sound, in seconds, whether it plays or not */
    static void Seek(FSoundEditorData& Data, class MEditor& Editor, float Time);

    /** Turns playing again and again on or off, also for the sound that plays now */
    static void SetLoop(FSoundEditorData& Data, class MEditor& Editor, bool bLoop);

    /** True while the sound plays */
    [[nodiscard]] static bool IsPlaying(const FSoundEditorData& Data, class MEditor& Editor);

    /** Where the sound is now, or where the next Play starts, in seconds */
    [[nodiscard]] static float GetTime(const FSoundEditorData& Data, class MEditor& Editor);

    /** The sound; null when it cannot be read */
    [[nodiscard]] static TSharedPtr<class ASoundAsset> FindSound(const FSoundEditorData& Data, class MEditor& Editor);

    /** The wave of Sound as Columns heights from 0 to 1 */
    [[nodiscard]] static const TArray<float>& GetWave(FSoundEditorData& Data, const class ASoundAsset& Sound, int32 Columns);

    /** Time as people read it, such as "0.42 s" or "2:07" */
    [[nodiscard]] static FString FormatTime(float Time);
};
