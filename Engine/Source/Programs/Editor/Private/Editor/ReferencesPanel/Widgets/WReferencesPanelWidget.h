#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/ReferencesPanel/Types/FReferencesData.h"

// Draws the panel of MReferencesTool
class WReferencesPanelWidget final
{
public: // Functions
    /** Draws for MReferencesTool, which holds what this refers to */
    WReferencesPanelWidget(class MEditor& InEditor, FReferencesData& InData);

    /** Draws the panel */
    void Draw();

private: // Functions
    /** Which asset, how many levels and which sides */
    void DrawBar();

    /** The boxes and their lines; a click moves to that asset */
    void DrawGraph(FVector2 Size);

    /** The picked asset: its path, what is wrong, and what a delete breaks */
    void DrawDetails(FVector2 Size);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The links and the graph */
    FReferencesData& Data;
};
