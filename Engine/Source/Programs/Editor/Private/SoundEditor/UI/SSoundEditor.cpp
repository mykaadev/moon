#include "SoundEditor/UI/SSoundEditor.h"

#include "Audio/MSound.h"
#include "Menus/UI/SMenuList.h"
#include "SoundEditor/Library/FSoundEditor.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"

// The width of a column of the wave and the gap after it, in UI pixels
static constexpr float ColumnWidth = 3.0f;
static constexpr float ColumnGap = 1.0f;

// The share of the room above and below the middle that the loudest sample takes
static constexpr float WaveShare = 0.8f;

SSoundEditor::SSoundEditor(MEditor& InEditor, FSoundEditorData& InData)
    : Editor(InEditor), Data(InData)
{
}

void SSoundEditor::Draw(FVector2 Size)
{
    SUI::BeginRegion("SoundEditor", Size);
    if (const TSharedPtr<MSound> Sound = FSoundEditor::FindSound(Data, Editor); Sound.IsValid())
    {
        DrawBar(*Sound);
        DrawWave(*Sound, SUI::GetAvailableSize());
    }
    else
    {
        SUI::Message(EUITone::Error, "The sound cannot be read. Export it again as a .wav or .ogg file.");
    }
    SUI::EndRegion();
}

void SSoundEditor::DrawBar(const MSound& Sound)
{
    // Space plays and stops while the tab has the keyboard
    const bool bPlaying = FSoundEditor::IsPlaying(Data, Editor);
    const bool bSpace = SUI::IsPanelFocused() && !SUI::WantsKeyboard();
    if (bSpace)
    {
        SUI::HoldShortcut("Space");
    }
    const bool bPressed = SUI::Button(bPlaying ? "Stop" : "Play", EUIButton::Secondary, bPlaying ? EUIIcon::Square : EUIIcon::Play);
    SUI::Tooltip(bPlaying ? "Stop (Space)\nStops the sound." : "Play (Space)\nPlays the sound.");
    if (bPressed || (bSpace && SUI::IsShortcutPressed("Space")))
    {
        if (bPlaying)
        {
            FSoundEditor::Stop(Data, Editor);
        }
        else
        {
            SMenuList::Notify(FSoundEditor::Play(Data, Editor));
        }
    }
    SUI::SameLine();
    bool bLoop = Data.bLoop;
    if (SUI::Checkbox("Loop", bLoop))
    {
        FSoundEditor::SetLoop(Data, Editor, bLoop);
    }
    SUI::Tooltip("Loop\nPlays the sound again each time it ends.");
    SUI::SameLine();
    SUI::AlignToFields();
    SUI::TextMono(FString::Format("{} / {}", FSoundEditor::FormatTime(FSoundEditor::GetTime(Data, Editor)),
        FSoundEditor::FormatTime(Sound.GetDuration())), EUITone::Muted);
}

void SSoundEditor::DrawWave(const MSound& Sound, FVector2 Size)
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const SUICanvas Canvas("SoundWave", Size);
    Canvas.FillRect(FVector2::Zero(), Size, Colors.Section);
    const float Step = SUI::Scaled(ColumnWidth + ColumnGap);
    const int32 Columns = FMath::Max(static_cast<int32>(Size.X / Step), 1);
    const float Width = static_cast<float>(Columns) * Step;
    const float Duration = FMath::Max(Sound.GetDuration(), 0.001f);
    const float Head = FMath::Clamp(FSoundEditor::GetTime(Data, Editor) / Duration, 0.0f, 1.0f) * Width;
    const float Middle = FMath::Round(Size.Y * 0.5f);

    // What has played is bright, the rest is dim
    const TArray<float>& Wave = FSoundEditor::GetWave(Data, Sound, Columns);
    for (int32 Column = 0; Column < Wave.Num(); ++Column)
    {
        const float Left = static_cast<float>(Column) * Step;
        const float Half = FMath::Max(Wave[Column] * Middle * WaveShare, SUI::Scaled(0.5f));
        Canvas.FillRect(FVector2(Left, Middle - Half), FVector2(Left + SUI::Scaled(ColumnWidth), Middle + Half),
            Left < Head ? Colors.Accent : Colors.TextFaint);
    }
    Canvas.Line(FVector2(Head, 0.0f), FVector2(Head, Size.Y), Colors.Text, SUI::Scaled(1.0f));

    if (Canvas.WasPressed() || Canvas.IsDragging(EUIMouseButton::Left))
    {
        FSoundEditor::Seek(Data, Editor, FMath::Clamp(Canvas.GetMousePosition().X / Width, 0.0f, 1.0f) * Duration);
    }
    if (Canvas.IsHovered())
    {
        SUI::Tooltip(FSoundEditor::FormatTime(FMath::Clamp(Canvas.GetMousePosition().X / Width, 0.0f, 1.0f) * Duration));
    }
}
