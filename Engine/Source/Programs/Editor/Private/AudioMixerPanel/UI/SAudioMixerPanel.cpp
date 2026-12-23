#include "AudioMixerPanel/UI/SAudioMixerPanel.h"

#include "Application/MApplication.h"
#include "AudioMixerPanel/Library/FAudioMixer.h"
#include "MEditor.h"
#include "Menus/UI/SMenuList.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"
#include "UI/Widgets/SUIScopes.h"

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

SAudioMixerPanel::SAudioMixerPanel(MEditor& InEditor)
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

void SAudioMixerPanel::Draw()
{
    const float Rate = Editor.GetApplication().GetFrameRate();
    const FAudioMixerView View = FAudioMixer::GetView(Data, Editor, Rate > 0.0f ? 1.0f / Rate : 0.0f);
    const float Strips = SUI::Scaled((StripWidth + StripGap) * static_cast<float>(View.Strips.Num()));
    DrawStrips(View, FVector2(Strips, SUI::GetAvailableSize().Y));
    SUI::SameLine();
    SUI::BeginRegion("AudioMixer.Right", SUI::GetAvailableSize());
    DrawSounds(View);
    SUI::EndRegion();
}

void SAudioMixerPanel::DrawStrips(const FAudioMixerView& View, FVector2 Size)
{
    SUI::BeginRegion("AudioMixer.Strips", Size);
    const float Height = SUI::GetAvailableSize().Y;
    for (int32 Index = 0; Index < View.Strips.Num(); ++Index)
    {
        if (Index > 0)
        {
            SUI::SameLine(StripGap);
        }
        SUI::BeginGroup();
        DrawStrip(View.Strips[Index], Index, Height);
        SUI::EndGroup();
    }
    SUI::EndRegion();
}

void SAudioMixerPanel::DrawStrip(const FAudioStripView& Strip, int32 Index, float Height)
{
    const SUIIdScope Scope(Strip.Name);
    const float Rest = SUI::GetFieldHeight() + SUI::GetItemSpacing().Y * 2.0f;
    DrawFader(Strip, Index, FVector2(SUI::Scaled(StripWidth), FMath::Max(Height - Rest, SUI::Scaled(LeastFader))));

    // Mute, then the volume
    if (SUI::Button("Mute", Strip.bMuted ? EUIButton::Alert : EUIButton::Secondary))
    {
        FAudioMixer::ToggleMute(Editor, Index);
    }
    SUI::Tooltip(Strip.bMuted ? "Muted; click to hear it again" : "Mute; not saved");
    SUI::SameLine();
    SUI::AlignToFields();
    SUI::TextInFont(FAudioMixer::FormatDecibels(Strip.Volume), EUIFont::MonoSmall, Strip.bMuted ? EUITone::Quiet : EUITone::Normal);
}

void SAudioMixerPanel::DrawFader(const FAudioStripView& Strip, int32 Index, FVector2 Size)
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const SUICanvas Canvas("Fader", Size);
    Canvas.FillRect(FVector2::Zero(), Size, Colors.Section, SUI::Scaled(4.0f));
    const float NameHeight = SUI::GetLineHeight(EUIFont::Strong) + SUI::Scaled(4.0f);
    {
        const SUIFontScope Strong(EUIFont::Strong);
        Canvas.Text(FVector2(SUI::Scaled(MeterLeft), SUI::Scaled(4.0f)), Strip.Name, Strip.bMuted ? Colors.TextQuiet : Colors.Text);
    }
    const float Margin = SUI::Scaled(10.0f);
    const float Bottom = Size.Y - Margin;
    const float Reach = Size.Y - Margin * 2.0f - NameHeight;
    const auto GetTop = [Bottom, Reach](float Volume)
    {
        return Bottom - FAudioMixer::GetPlace(Volume) * Reach;
    };

    // The marks, then a bar for each side with the peak as a line over it
    const float TextHeight = SUI::GetLineHeight(EUIFont::MonoSmall);
    {
        const SUIFontScope Small(EUIFont::MonoSmall);
        for (int32 Mark = 0; Mark < GetArrayCount(MarkVolumes); ++Mark)
        {
            const float Top = FMath::Round(GetTop(MarkVolumes[Mark]));
            Canvas.Line(FVector2(SUI::Scaled(MeterLeft), Top), FVector2(SUI::Scaled(MarksLeft - 4.0f), Top), Colors.Line);
            Canvas.Text(FVector2(SUI::Scaled(MarksLeft), Top - FMath::Round(TextHeight * 0.5f)), MarkTexts[Mark], Colors.TextFaint);
        }
    }
    const float Levels[] = {Strip.Level.X, Strip.Level.Y};
    const float Peaks[] = {Strip.Peak.X, Strip.Peak.Y};
    for (int32 Side = 0; Side < 2; ++Side)
    {
        const float Left = SUI::Scaled(MeterLeft + (MeterWidth + 3.0f) * static_cast<float>(Side));
        const float Right = Left + SUI::Scaled(MeterWidth);
        const FColor Color = Levels[Side] > LoudLevel ? Colors.Error : (Levels[Side] > WarningLevel ? Colors.Warning : Colors.Ok);
        Canvas.FillRect(FVector2(Left, Bottom - Reach), FVector2(Right, Bottom), Colors.Field);
        Canvas.FillRect(FVector2(Left, GetTop(Levels[Side])), FVector2(Right, Bottom), Color);
        if (Peaks[Side] > 0.0f)
        {
            Canvas.Line(FVector2(Left, GetTop(Peaks[Side])), FVector2(Right, GetTop(Peaks[Side])), Colors.Text, SUI::Scaled(1.0f));
        }
    }

    // The fader: its rail and its handle
    const float Middle = SUI::Scaled(FaderLeft);
    const float Handle = GetTop(Strip.Volume);
    Canvas.FillRect(FVector2(Middle - SUI::Scaled(1.0f), Bottom - Reach), FVector2(Middle + SUI::Scaled(1.0f), Bottom), Colors.ControlLine);
    Canvas.FillRect(FVector2(Middle - SUI::Scaled(9.0f), Handle - SUI::Scaled(4.0f)), FVector2(Middle + SUI::Scaled(9.0f), Handle + SUI::Scaled(4.0f)),
        Strip.bMuted ? Colors.TextQuiet : Colors.Accent, SUI::Scaled(2.0f));

    // A left press anywhere over the strip takes the fader; a double click puts it at full volume
    const float Volume = FAudioMixer::GetVolume((Bottom - Canvas.GetMousePosition().Y) / Reach);
    if (Canvas.WasDoubleClicked())
    {
        Data.Dragged = IndexNone;
        SMenuList::Notify(FAudioMixer::SaveVolume(Editor, Index, 1.0f));
    }
    else if (Canvas.WasClicked())
    {
        Data.Dragged = Index;
    }
    if (Data.Dragged == Index)
    {
        FAudioMixer::HearVolume(Editor, Index, Volume);
        if (!Canvas.IsDragging(EUIMouseButton::Left) && !Canvas.WasClicked())
        {
            // Saved once, when it is let go
            Data.Dragged = IndexNone;
            SMenuList::Notify(FAudioMixer::SaveVolume(Editor, Index, Volume));
        }
    }
    if (Canvas.IsHovered())
    {
        SUI::Tooltip(FString::Format("{}\nDrag to change it, double-click for full volume. Saved in the project.", Strip.Setting));
    }
}

void SAudioMixerPanel::DrawSounds(const FAudioMixerView& View)
{
    const float ResetWidth = SUI::GetButtonWidth("Reset All Volumes");
    SUI::SetNextWidth(SUI::GetAvailableSize().X - ResetWidth - SUI::GetItemSpacing().X);
    (void)SUI::SearchBox("AudioMixer.Search", Data.Search, "Search sounds");
    SUI::SameLine();
    if (SUI::Button("Reset All Volumes"))
    {
        SMenuList::Notify(FAudioMixer::Reset(Data, Editor));
    }
    SUI::Tooltip("Every volume back to default, saved in the project.");
    SUI::TextInFont(View.Summary, EUIFont::Small, EUITone::Faint);
    if (View.Sounds.IsEmpty())
    {
        SUI::Text(Data.Search.IsEmpty() ? "Nothing plays. Press Play to hear the game." : "No sound that plays matches.", EUITone::Faint);
        return;
    }
    const FUIColumn Columns[] = {
        FUIColumn::Stretched("Sound"),
        FUIColumn::Fixed("Group", 80.0f),
        FUIColumn::Fixed("Volume", 60.0f),
        FUIColumn::Fixed("Distance", 80.0f),
        FUIColumn::Fixed("Side", 90.0f),
    };
    if (!SUI::BeginTable("AudioMixer.Sounds", Columns))
    {
        return;
    }
    for (const FAudioSoundView& Sound : View.Sounds)
    {
        const EUITone Tone = Sound.bSilent ? EUITone::Quiet : EUITone::Normal;
        SUI::TableRow();
        SUI::TableColumn();
        SUI::Text(Sound.Name, Tone);
        if (Sound.bLoop)
        {
            SUI::SameLine();
            SUI::Tag("loop", EUITone::Muted);
        }
        SUI::TableColumn();
        SUI::Text(Sound.Bus, EUITone::Muted);
        SUI::TableColumn();
        SUI::TextInFont(Sound.Volume, EUIFont::MonoSmall, Tone);
        SUI::TableColumn();
        SUI::TextInFont(Sound.Distance, EUIFont::MonoSmall, EUITone::Muted);
        SUI::TableColumn();
        SUI::TextInFont(FAudioMixer::FormatSide(Sound.Pan), EUIFont::MonoSmall, EUITone::Muted);
    }
    SUI::EndTable();
}
