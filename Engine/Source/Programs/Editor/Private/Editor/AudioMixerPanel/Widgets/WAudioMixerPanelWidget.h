#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/AudioMixerPanel/Types/FAudioMixerData.h"

// Draws the panel of MAudioMixerTool
class WAudioMixerPanelWidget final
{
public: // Functions
    /** Draws for MAudioMixerTool */
    explicit WAudioMixerPanelWidget(class MEditor& InEditor);

    /** Draws the panel */
    void Draw();

private: // Functions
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
