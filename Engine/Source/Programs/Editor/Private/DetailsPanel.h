#pragma once

#include "CoreMinimal.h"

// The Details panel (Level.Details): the selected entity's name, its transform (location,
// rotation as roll, pitch and yaw in degrees, and scale), and the names of its components.
// Edits apply at once, to the edit world or to the play world
//
// Owner of:   nothing
// Writes:     Start, Stop
// Reads:      nothing
// Events:     none
// Uses:       the editor, the UI layer
// Saved:      nothing
class SDetailsPanel final
{
public: // Functions
    /** The details of InEditor */
    explicit SDetailsPanel(class MEditor& InEditor);

    /** Registers the panel */
    void Start();

    /** Removes the panel */
    void Stop();

private:
    /** Draws the panel */
    void Draw();

    /** Draws three number fields for Value, labelled by Label, each Speed per pixel dragged; true when one changed */
    [[nodiscard]] static bool DrawVector(FStringView Label, FVector& Value, float Speed, FStringView Unit);

private: // Variables
    /** The editor */
    class MEditor& Editor;
};
