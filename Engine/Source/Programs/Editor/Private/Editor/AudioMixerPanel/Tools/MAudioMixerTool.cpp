#include "Editor/AudioMixerPanel/Tools/MAudioMixerTool.h"

#include "Application/Objects/MApplication.h"
#include "Editor/AudioMixerPanel/Libraries/LAudioMixerLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "EditorFramework/Menus/Widgets/WMenuListWidget.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Objects/MUIScopes.h"
#include "UI/Widgets/WUICanvasWidget.h"

// The width of a strip and the gap after it, in UI pixels
static constexpr float StripWidth = 108.0f;
static constexpr float StripGap = 6.0f;

// The width of a meter's bar, and where the bars, the fader and the marks stand in a strip
static constexpr float MeterWidth = 7.0f;
static constexpr float MeterLeft = 8.0f;
static constexpr float FaderLeft = 44.0f;
static constexpr float MarksLeft = 62.0f;

// The least height of a fader
static constexpr float LeastFader = 60.0f;

// The share of the scale above which a meter warns, and above which it is too loud
static constexpr float WarningLevel = 0.7f;
static constexpr float LoudLevel = 1.0f;

// The volumes that have a mark beside the fader, with what they say
static constexpr float MarkVolumes[] = {1.0f, 0.501f, 0.251f, 0.0631f, 0.00398f};
static constexpr FStringView MarkTexts[] = {"0", "-6", "-12", "-24", "-48"};
static_assert(GetArrayCount(MarkVolumes) == GetArrayCount(MarkTexts));

MAudioMixerTool::MAudioMixerTool(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor)
{
    FUIPanelDesc Panel(FEditorPanels::AudioMixer, "Audio Mixer");
    Panel.Group = FUIPanelGroups::Debug;
    Panel.Icon = EUIIcon::Music;
    Panel.DefaultDock = EUIDock::Bottom;
    Panel.DefaultSize = FVector2(900.0f, 320.0f);
    Panel.Draw = [this]()
    {
        Draw();
    };
    RegisterPanel(MoveTemp(Panel));
}

void MAudioMixerTool::Draw()
{
    const float Rate = Editor.GetApplication().GetFrameRate();
    const FAudioMixerView View = LAudioMixerLibrary::GetView(Data, Editor, Rate > 0.0f ? 1.0f / Rate : 0.0f);
    const float Strips = LUILibrary::Scaled((StripWidth + StripGap) * static_cast<float>(View.Strips.Num()));
    DrawStrips(View, FVector2(Strips, LUILibrary::GetAvailableSize().Y));
    LUILibrary::SameLine();
    LUILibrary::BeginRegion("AudioMixer.Right", LUILibrary::GetAvailableSize());
    DrawSounds(View);
    LUILibrary::EndRegion();
}

void MAudioMixerTool::DrawStrips(const FAudioMixerView& View, FVector2 Size)
{
    LUILibrary::BeginRegion("AudioMixer.Strips", Size);
    const float Height = LUILibrary::GetAvailableSize().Y;
    for (int32 Index = 0; Index < View.Strips.Num(); ++Index)
    {
        if (Index > 0)
        {
            LUILibrary::SameLine(StripGap);
        }
        LUILibrary::BeginGroup();
        DrawStrip(View.Strips[Index], Index, Height);
        LUILibrary::EndGroup();
    }
    LUILibrary::EndRegion();
}

void MAudioMixerTool::DrawStrip(const FAudioStripView& Strip, int32 Index, float Height)
{
    const MUIIdScope Scope(Strip.Name);
    const float Rest = LUILibrary::GetFieldHeight() + LUILibrary::GetItemSpacing().Y * 2.0f;
    DrawFader(Strip, Index, FVector2(LUILibrary::Scaled(StripWidth), LMathLibrary::Max(Height - Rest, LUILibrary::Scaled(LeastFader))));

    // Mute, then the volume
    if (LUILibrary::Button("Mute", Strip.bMuted ? EUIButton::Alert : EUIButton::Secondary))
    {
        LAudioMixerLibrary::ToggleMute(Editor, Index);
    }
    LUILibrary::Tooltip(Strip.bMuted ? "Muted; click to hear it again" : "Mute; not saved");
    LUILibrary::SameLine();
    LUILibrary::AlignToFields();
    LUILibrary::TextInFont(LAudioMixerLibrary::FormatDecibels(Strip.Volume), EUIFont::MonoSmall, Strip.bMuted ? EUITone::Quiet : EUITone::Normal);
}

void MAudioMixerTool::DrawFader(const FAudioStripView& Strip, int32 Index, FVector2 Size)
{
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const WUICanvasWidget Canvas("Fader", Size);
    Canvas.FillRect(FVector2::Zero(), Size, Colors.Section, LUILibrary::Scaled(4.0f));
    const float NameHeight = LUILibrary::GetLineHeight(EUIFont::Strong) + LUILibrary::Scaled(4.0f);
    {
        const MUIFontScope Strong(EUIFont::Strong);
        Canvas.Text(FVector2(LUILibrary::Scaled(MeterLeft), LUILibrary::Scaled(4.0f)), Strip.Name, Strip.bMuted ? Colors.TextQuiet : Colors.Text);
    }
    const float Margin = LUILibrary::Scaled(10.0f);
    const float Bottom = Size.Y - Margin;
    const float Reach = Size.Y - Margin * 2.0f - NameHeight;
    const auto GetTop = [Bottom, Reach](float Volume)
    {
        return Bottom - LAudioMixerLibrary::GetPlace(Volume) * Reach;
    };

    // The marks, then a bar for each side with the peak as a line over it
    const float TextHeight = LUILibrary::GetLineHeight(EUIFont::MonoSmall);
    {
        const MUIFontScope Small(EUIFont::MonoSmall);
        for (int32 Mark = 0; Mark < GetArrayCount(MarkVolumes); ++Mark)
        {
            const float Top = LMathLibrary::Round(GetTop(MarkVolumes[Mark]));
            Canvas.Line(FVector2(LUILibrary::Scaled(MeterLeft), Top), FVector2(LUILibrary::Scaled(MarksLeft - 4.0f), Top), Colors.Line);
            Canvas.Text(FVector2(LUILibrary::Scaled(MarksLeft), Top - LMathLibrary::Round(TextHeight * 0.5f)), MarkTexts[Mark], Colors.TextFaint);
        }
    }
    const float Levels[] = {Strip.Level.X, Strip.Level.Y};
    const float Peaks[] = {Strip.Peak.X, Strip.Peak.Y};
    for (int32 Side = 0; Side < 2; ++Side)
    {
        const float Left = LUILibrary::Scaled(MeterLeft + (MeterWidth + 3.0f) * static_cast<float>(Side));
        const float Right = Left + LUILibrary::Scaled(MeterWidth);
        const FColor Color = Levels[Side] > LoudLevel ? Colors.Error : (Levels[Side] > WarningLevel ? Colors.Warning : Colors.Ok);
        Canvas.FillRect(FVector2(Left, Bottom - Reach), FVector2(Right, Bottom), Colors.Field);
        Canvas.FillRect(FVector2(Left, GetTop(Levels[Side])), FVector2(Right, Bottom), Color);
        if (Peaks[Side] > 0.0f)
        {
            Canvas.Line(FVector2(Left, GetTop(Peaks[Side])), FVector2(Right, GetTop(Peaks[Side])), Colors.Text, LUILibrary::Scaled(1.0f));
        }
    }

    // The fader: its rail and its handle
    const float Middle = LUILibrary::Scaled(FaderLeft);
    const float Handle = GetTop(Strip.Volume);
    Canvas.FillRect(FVector2(Middle - LUILibrary::Scaled(1.0f), Bottom - Reach), FVector2(Middle + LUILibrary::Scaled(1.0f), Bottom), Colors.ControlLine);
    Canvas.FillRect(FVector2(Middle - LUILibrary::Scaled(9.0f), Handle - LUILibrary::Scaled(4.0f)), FVector2(Middle + LUILibrary::Scaled(9.0f), Handle + LUILibrary::Scaled(4.0f)),
        Strip.bMuted ? Colors.TextQuiet : Colors.Accent, LUILibrary::Scaled(2.0f));

    // A left press anywhere over the strip takes the fader; a double click puts it at full volume
    const float Volume = LAudioMixerLibrary::GetVolume((Bottom - Canvas.GetMousePosition().Y) / Reach);
    if (Canvas.WasDoubleClicked())
    {
        Data.Dragged = IndexNone;
        WMenuListWidget::Notify(LAudioMixerLibrary::SaveVolume(Editor, Index, 1.0f));
    }
    else if (Canvas.WasClicked())
    {
        Data.Dragged = Index;
    }
    if (Data.Dragged == Index)
    {
        LAudioMixerLibrary::HearVolume(Editor, Index, Volume);
        if (!Canvas.IsDragging(EUIMouseButton::Left) && !Canvas.WasClicked())
        {
            // Saved once, when it is let go
            Data.Dragged = IndexNone;
            WMenuListWidget::Notify(LAudioMixerLibrary::SaveVolume(Editor, Index, Volume));
        }
    }
    if (Canvas.IsHovered())
    {
        LUILibrary::Tooltip(FString::Format("{}\nDrag to change it, double-click for full volume. Saved in the project.", Strip.Setting));
    }
}

void MAudioMixerTool::DrawSounds(const FAudioMixerView& View)
{
    const float ResetWidth = LUILibrary::GetButtonWidth("Reset All Volumes");
    LUILibrary::SetNextWidth(LUILibrary::GetAvailableSize().X - ResetWidth - LUILibrary::GetItemSpacing().X);
    (void)LUILibrary::SearchBox("AudioMixer.Search", Data.Search, "Search sounds");
    LUILibrary::SameLine();
    if (LUILibrary::Button("Reset All Volumes"))
    {
        WMenuListWidget::Notify(LAudioMixerLibrary::Reset(Data, Editor));
    }
    LUILibrary::Tooltip("Every volume back to default, saved in the project.");
    LUILibrary::TextInFont(View.Summary, EUIFont::Small, EUITone::Faint);
    if (View.Sounds.IsEmpty())
    {
        LUILibrary::Text(Data.Search.IsEmpty() ? "Nothing plays. Press Play to hear the game." : "No sound that plays matches.", EUITone::Faint);
        return;
    }
    const FUIColumn Columns[] = {
        FUIColumn::Stretched("Sound"),
        FUIColumn::Fixed("Group", 80.0f),
        FUIColumn::Fixed("Volume", 60.0f),
        FUIColumn::Fixed("Distance", 80.0f),
        FUIColumn::Fixed("Side", 90.0f),
    };
    if (!LUILibrary::BeginTable("AudioMixer.Sounds", Columns))
    {
        return;
    }
    for (const FAudioSoundView& Sound : View.Sounds)
    {
        const EUITone Tone = Sound.bSilent ? EUITone::Quiet : EUITone::Normal;
        LUILibrary::TableRow();
        LUILibrary::TableColumn();
        LUILibrary::Text(Sound.Name, Tone);
        if (Sound.bLoop)
        {
            LUILibrary::SameLine();
            LUILibrary::Tag("loop", EUITone::Muted);
        }
        LUILibrary::TableColumn();
        LUILibrary::Text(Sound.Bus, EUITone::Muted);
        LUILibrary::TableColumn();
        LUILibrary::TextInFont(Sound.Volume, EUIFont::MonoSmall, Tone);
        LUILibrary::TableColumn();
        LUILibrary::TextInFont(Sound.Distance, EUIFont::MonoSmall, EUITone::Muted);
        LUILibrary::TableColumn();
        LUILibrary::TextInFont(LAudioMixerLibrary::FormatSide(Sound.Pan), EUIFont::MonoSmall, EUITone::Muted);
    }
    LUILibrary::EndTable();
}
