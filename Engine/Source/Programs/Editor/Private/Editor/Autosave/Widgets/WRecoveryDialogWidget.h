#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/Autosave/Types/FAutosaveData.h"

// The question after a crash: bring the unsaved work back, or throw it away
class WRecoveryDialogWidget final
{
public: // Functions
    WRecoveryDialogWidget() = delete;

    /** Draws the question while it is open, each frame */
    static void Draw(FAutosaveData& Data, class MEditor& Editor);

private:
    /** Draws a row for a document: its icon, its name and when its work was kept */
    static void DrawDocument(const FAutosaveData& Data, class MEditor& Editor, int32 Index);

private: // Constants
    /** The dialog's id */
    static constexpr FStringView DialogId = "Editor.Recovery";

    /** The height of a row */
    static constexpr float RowHeight = 24.0f;
};
