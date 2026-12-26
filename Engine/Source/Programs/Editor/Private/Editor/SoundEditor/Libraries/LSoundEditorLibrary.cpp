#include "Editor/SoundEditor/Libraries/LSoundEditorLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Audio/Assets/ASoundAsset.h"
#include "Audio/Subsystems/SAudioSubsystem.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/Thumbnails/Libraries/LAssetThumbnailsLibrary.h"

// A sound of at least this many seconds shows minutes
static constexpr float MinuteSeconds = 60.0f;

TResult<FString> LSoundEditorLibrary::Play(FSoundEditorData& Data, MEditor& Editor)
{
    SAudioSubsystem& Audio = Editor.GetApplication().GetSubsystem<SAudioSubsystem>();
    Audio.Stop(Data.Hearing);
    const TSharedPtr<ASoundAsset> Sound = FindSound(Data, Editor);
    if (!Sound.IsValid())
    {
        return MakeError("The sound cannot be read.");
    }
    FSoundParams Params;
    Params.bLoop = Data.bLoop;
    Data.Hearing = Audio.Play(Sound, Params);
    if (Data.Start > 0.0f)
    {
        Audio.Seek(Data.Hearing, Data.Start);
    }
    Data.Start = 0.0f;
    return FString();
}

void LSoundEditorLibrary::Stop(FSoundEditorData& Data, MEditor& Editor)
{
    Editor.GetApplication().GetSubsystem<SAudioSubsystem>().Stop(Data.Hearing);
    Data.Start = 0.0f;
}

void LSoundEditorLibrary::Seek(FSoundEditorData& Data, MEditor& Editor, float Time)
{
    if (IsPlaying(Data, Editor))
    {
        Editor.GetApplication().GetSubsystem<SAudioSubsystem>().Seek(Data.Hearing, Time);
        return;
    }
    Data.Start = LMathLibrary::Max(Time, 0.0f);
}

void LSoundEditorLibrary::SetLoop(FSoundEditorData& Data, MEditor& Editor, bool bLoop)
{
    Data.bLoop = bLoop;
    Editor.GetApplication().GetSubsystem<SAudioSubsystem>().SetLoop(Data.Hearing, bLoop);
}

bool LSoundEditorLibrary::IsPlaying(const FSoundEditorData& Data, MEditor& Editor)
{
    return Editor.GetApplication().GetSubsystem<SAudioSubsystem>().IsPlaying(Data.Hearing);
}

float LSoundEditorLibrary::GetTime(const FSoundEditorData& Data, MEditor& Editor)
{
    return Editor.GetApplication().GetSubsystem<SAudioSubsystem>().GetTime(Data.Hearing).Get(Data.Start);
}

TSharedPtr<ASoundAsset> LSoundEditorLibrary::FindSound(const FSoundEditorData& Data, MEditor& Editor)
{
    return LAssetThumbnailsLibrary::FindSound(Editor, Data.Asset);
}

const TArray<float>& LSoundEditorLibrary::GetWave(FSoundEditorData& Data, const ASoundAsset& Sound, int32 Columns)
{
    if (Data.Wave.Num() != Columns)
    {
        Data.Wave = Sound.GetPeaks(Columns);
    }
    return Data.Wave;
}

FString LSoundEditorLibrary::FormatTime(float Time)
{
    if (Time < MinuteSeconds)
    {
        return FString::Format("{:.2f} s", Time);
    }
    const int32 Seconds = static_cast<int32>(Time);
    return FString::Format("{}:{:02}", Seconds / 60, Seconds % 60);
}
