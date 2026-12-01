#pragma once

#include "CoreMinimal.h"
#include "World/World.h"

// The Outliner panel (Level.Outliner): every entity of the shown world, children under their
// parents, with a search by name. Clicking one selects it; + adds an empty entity
//
// Owner of:   the search text
// Writes:     Start, Stop
// Reads:      nothing
// Events:     none
// Uses:       the editor, the UI layer
// Saved:      nothing
class SOutlinerPanel final
{
public: // Functions
    /** The outliner of InEditor */
    explicit SOutlinerPanel(class MEditor& InEditor);

    /** Registers the panel */
    void Start();

    /** Removes the panel */
    void Stop();

private:
    /** One entity of the list */
    struct FRow final
    {
        /** The entity */
        FEntity Entity;

        /** Its parent, or an invalid handle */
        FEntity Parent;
    };

    /** Draws the panel */
    void Draw();

    /** Draws Row and, below it, its children, Depth steps in */
    void DrawRow(const FRow& Row, const TArray<FRow>& Rows, int32 Depth, int32& Index);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** Text that the names must contain */
    FString Search;
};
