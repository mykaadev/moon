#pragma once

#include "Core/CoreMinimal.h"
#include "EditorFramework/Views/Types/FEditorViewPose.h"

// How many panes the viewport shows
enum class EViewportLayout : uint8
{
    One,  // One view
    Two,  // Two views side by side
    Four, // Four views in a grid
};

// The viewport's panes as a restart keeps them
struct FViewportViews final
{
    /** How many panes it shows */
    MPROPERTY()
    EViewportLayout Layout = EViewportLayout::One;

    /** The pane the commands and keys act on */
    MPROPERTY()
    int32 ActivePane = 0;

    /** Each pane's view, in order */
    MPROPERTY()
    TArray<FEditorViewPose> Poses;
};
