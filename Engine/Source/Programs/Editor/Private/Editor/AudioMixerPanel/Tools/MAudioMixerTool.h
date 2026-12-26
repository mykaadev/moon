#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/AudioMixerPanel/Widgets/WAudioMixerPanelWidget.h"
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

private: // Variables
    /** Draws the panel */
    WAudioMixerPanelWidget Widget;
};
