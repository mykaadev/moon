#pragma once

#include "CoreMinimal.h"
#include "World/World.h"

// The Details panel (Level.Details): the selected entity's name, then each of its reflected
// components with its properties, the names of the others, and buttons to add a component or
// delete the entity. Edits apply at once, to the edit world or to the play world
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

    /** Draws Add Component and its menu of the registered components that Entity does not have */
    void DrawAddComponent(FEntity Entity);

private: // Variables
    /** The editor */
    class MEditor& Editor;
};
