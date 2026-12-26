#include "Editor/SoundEditor/Widgets/WSoundEditorWidget.h"

#include "Audio/Assets/ASoundAsset.h"
#include "Editor/SoundEditor/Libraries/LSoundEditorLibrary.h"
#include "EditorFramework/Menus/Widgets/WMenuListWidget.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Widgets/WUICanvasWidget.h"

// The width of a column of the wave and the gap after it, in UI pixels
static constexpr float ColumnWidth = 3.0f;
static constexpr float ColumnGap = 1.0f;

// The share of the room above and below the middle that the loudest sample takes
static constexpr float WaveShare = 0.8f;

WSoundEditorWidget::WSoundEditorWidget(MEditor& InEditor, FSoundEditorData& InData)
    : Editor(InEditor), Data(InData)
{
}

void WSoundEditorWidget::Draw(FVector2 Size)
{
    LUILibrary::BeginRegion("SoundEditor", Size);
    if (const TSharedPtr<ASoundAsset> Sound = LSoundEditorLibrary::FindSound(Data, Editor); Sound.IsValid())
    {
        DrawBar(*Sound);
        DrawWave(*Sound, LUILibrary::GetAvailableSize());
    }
    else
    {
        LUILibrary::Message(EUITone::Error, "The sound cannot be read. Export it again as a .wav or .ogg file.");
    }
    LUILibrary::EndRegion();
}

void WSoundEditorWidget::DrawBar(const ASoundAsset& Sound)
{
    // Space plays and stops while the tab has the keyboard
    const bool bPlaying = LSoundEditorLibrary::IsPlaying(Data, Editor);
    const bool bSpace = LUILibrary::IsPanelFocused() && !LUILibrary::WantsKeyboard();
    if (bSpace)
    {
        LUILibrary::HoldShortcut("Space");
    }
    const bool bPressed = LUILibrary::Button(bPlaying ? "Stop" : "Play", EUIButton::Secondary, bPlaying ? EUIIcon::Square : EUIIcon::Play);
    LUILibrary::Tooltip(bPlaying ? "Stop (Space)\nStops the sound." : "Play (Space)\nPlays the sound.");
    if (bPressed || (bSpace && LUILibrary::IsShortcutPressed("Space")))
    {
        if (bPlaying)
        {
            LSoundEditorLibrary::Stop(Data, Editor);
        }
        else
        {
            WMenuListWidget::Notify(LSoundEditorLibrary::Play(Data, Editor));
        }
    }
    LUILibrary::SameLine();
    bool bLoop = Data.bLoop;
    if (LUILibrary::Checkbox("Loop", bLoop))
    {
        LSoundEditorLibrary::SetLoop(Data, Editor, bLoop);
    }
    LUILibrary::Tooltip("Loop\nPlays the sound again each time it ends.");
    LUILibrary::SameLine();
    LUILibrary::AlignToFields();
    LUILibrary::TextMono(FString::Format("{} / {}", LSoundEditorLibrary::FormatTime(LSoundEditorLibrary::GetTime(Data, Editor)),
        LSoundEditorLibrary::FormatTime(Sound.GetDuration())), EUITone::Muted);
}

void WSoundEditorWidget::DrawWave(const ASoundAsset& Sound, FVector2 Size)
{
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const WUICanvasWidget Canvas("SoundWave", Size);
    Canvas.FillRect(FVector2::Zero(), Size, Colors.Section);
    const float Step = LUILibrary::Scaled(ColumnWidth + ColumnGap);
    const int32 Columns = LMathLibrary::Max(static_cast<int32>(Size.X / Step), 1);
    const float Width = static_cast<float>(Columns) * Step;
    const float Duration = LMathLibrary::Max(Sound.GetDuration(), 0.001f);
    const float Head = LMathLibrary::Clamp(LSoundEditorLibrary::GetTime(Data, Editor) / Duration, 0.0f, 1.0f) * Width;
    const float Middle = LMathLibrary::Round(Size.Y * 0.5f);

    // What has played is bright, the rest is dim
    const TArray<float>& Wave = LSoundEditorLibrary::GetWave(Data, Sound, Columns);
    for (int32 Column = 0; Column < Wave.Num(); ++Column)
    {
        const float Left = static_cast<float>(Column) * Step;
        const float Half = LMathLibrary::Max(Wave[Column] * Middle * WaveShare, LUILibrary::Scaled(0.5f));
        Canvas.FillRect(FVector2(Left, Middle - Half), FVector2(Left + LUILibrary::Scaled(ColumnWidth), Middle + Half),
            Left < Head ? Colors.Accent : Colors.TextFaint);
    }
    Canvas.Line(FVector2(Head, 0.0f), FVector2(Head, Size.Y), Colors.Text, LUILibrary::Scaled(1.0f));

    if (Canvas.WasPressed() || Canvas.IsDragging(EUIMouseButton::Left))
    {
        LSoundEditorLibrary::Seek(Data, Editor, LMathLibrary::Clamp(Canvas.GetMousePosition().X / Width, 0.0f, 1.0f) * Duration);
    }
    if (Canvas.IsHovered())
    {
        LUILibrary::Tooltip(LSoundEditorLibrary::FormatTime(LMathLibrary::Clamp(Canvas.GetMousePosition().X / Width, 0.0f, 1.0f) * Duration));
    }
}
