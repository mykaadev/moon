#include "Editor/AudioMixerPanel/Tools/MAudioMixerTool.h"

#include "Editor/Objects/MEditor.h"

// The volumes that have a mark beside the fader, with what they say
static constexpr float MarkVolumes[] = {1.0f, 0.501f, 0.251f, 0.0631f, 0.00398f};
static constexpr FStringView MarkTexts[] = {"0", "-6", "-12", "-24", "-48"};
static_assert(GetArrayCount(MarkVolumes) == GetArrayCount(MarkTexts));

MAudioMixerTool::MAudioMixerTool(MEditor& InEditor)
    : MEditorTool(InEditor), Widget(InEditor)
{
    FUIPanelDesc Panel(FEditorPanels::AudioMixer, "Audio Mixer");
    Panel.Group = FUIPanelGroups::Debug;
    Panel.Icon = EUIIcon::Music;
    Panel.DefaultDock = EUIDock::Bottom;
    Panel.DefaultSize = FVector2(900.0f, 320.0f);
    Panel.Draw = [this]()
    {
        Widget.Draw();
    };
    RegisterPanel(MoveTemp(Panel));
}
