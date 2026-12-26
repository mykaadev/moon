#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/AudioMixerPanel/Types/FAudioMixerData.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"

// The Audio Mixer (Debug.AudioMixer): a strip for each group of sounds, and the sounds that play
class MAudioMixerTool final : public MEditorTool
{
public: // Functions
    /** The tool's id, the id of its main panel */
    static constexpr FName ToolId = FEditorPanels::AudioMixer;

    /** An Audio Mixer for InEditor */
    explicit MAudioMixerTool(class MEditor& InEditor);

private: // Functions
    /** Draws the panel */
    void Draw();

    /** Draws the strips side by side in a region Size pixels big */
    void DrawStrips(const struct FAudioMixerView& View, FVector2 Size);

    /** Draws the strip Index: its fader, then mute and the volume */
    void DrawStrip(const struct FAudioStripView& Strip, int32 Index, float Height);

    /** Draws the name, the meters and the fader of the strip Index, and drags the fader */
    void DrawFader(const struct FAudioStripView& Strip, int32 Index, FVector2 Size);

    /** Draws the sounds that play */
    void DrawSounds(const struct FAudioMixerView& View);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** What the panel keeps between frames */
    FAudioMixerData Data;
};
