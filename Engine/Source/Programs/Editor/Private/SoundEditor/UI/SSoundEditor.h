#pragma once

#include "CoreMinimal.h"

// Draws a sound's tab: a bar with Play, the time and Loop over the wave
class SSoundEditor final
{
public: // Functions
    /** The tab of the sound in InData */
    SSoundEditor(class MEditor& InEditor, struct FSoundEditorData& InData);

    /** Draws the bar and the wave, Size pixels big together */
    void Draw(FVector2 Size);

private: // Functions
    /** Draws Play or Stop, the time and Loop */
    void DrawBar(const class MSound& Sound);

    /** Draws the wave; a press or a drag in it seeks */
    void DrawWave(const class MSound& Sound, FVector2 Size);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The tab's state */
    struct FSoundEditorData& Data;
};
