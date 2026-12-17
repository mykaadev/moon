#include "SoundEditor/Library/FSoundEditor.h"

#include "Application/MApplication.h"
#include "Audio/MAudio.h"
#include "Audio/MSound.h"
#include "MEditor.h"
#include "Thumbnails/Library/FAssetThumbnails.h"

// A sound of at least this many seconds shows minutes
static constexpr float MinuteSeconds = 60.0f;

TResult<FString> FSoundEditor::Play(FSoundEditorData& Data, MEditor& Editor)
{
    MAudio& Audio = Editor.GetApplication().GetSubsystem<MAudio>();
    Audio.Stop(Data.Hearing);
    const TSharedPtr<MSound> Sound = FindSound(Data, Editor);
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

void FSoundEditor::Stop(FSoundEditorData& Data, MEditor& Editor)
{
    Editor.GetApplication().GetSubsystem<MAudio>().Stop(Data.Hearing);
    Data.Start = 0.0f;
}

void FSoundEditor::Seek(FSoundEditorData& Data, MEditor& Editor, float Time)
{
    if (IsPlaying(Data, Editor))
    {
        Editor.GetApplication().GetSubsystem<MAudio>().Seek(Data.Hearing, Time);
        return;
    }
    Data.Start = FMath::Max(Time, 0.0f);
}

void FSoundEditor::SetLoop(FSoundEditorData& Data, MEditor& Editor, bool bLoop)
{
    Data.bLoop = bLoop;
    Editor.GetApplication().GetSubsystem<MAudio>().SetLoop(Data.Hearing, bLoop);
}

bool FSoundEditor::IsPlaying(const FSoundEditorData& Data, MEditor& Editor)
{
    return Editor.GetApplication().GetSubsystem<MAudio>().IsPlaying(Data.Hearing);
}

float FSoundEditor::GetTime(const FSoundEditorData& Data, MEditor& Editor)
{
    return Editor.GetApplication().GetSubsystem<MAudio>().GetTime(Data.Hearing).Get(Data.Start);
}

TSharedPtr<MSound> FSoundEditor::FindSound(const FSoundEditorData& Data, MEditor& Editor)
{
    return FAssetThumbnails::FindSound(Editor, Data.Asset);
}

const TArray<float>& FSoundEditor::GetWave(FSoundEditorData& Data, const MSound& Sound, int32 Columns)
{
    if (Data.Wave.Num() != Columns)
    {
        Data.Wave = Sound.GetPeaks(Columns);
    }
    return Data.Wave;
}

FString FSoundEditor::FormatTime(float Time)
{
    if (Time < MinuteSeconds)
    {
        return FString::Format("{:.2f} s", Time);
    }
    const int32 Seconds = static_cast<int32>(Time);
    return FString::Format("{}:{:02}", Seconds / 60, Seconds % 60);
}
