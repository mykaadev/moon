#pragma once

#include "Core/CoreMinimal.h"
#include "EditorFramework/EditorSettings/Types/EditorSettingsTypes.h"

// What a person chose in the editor, kept between runs
struct FEditorSettings final
{
    /** The area of these settings */
    static constexpr FStringView Prefix = "editor";

    /** The section of the settings panels that shows them */
    static constexpr FStringView Section = "Editor";

    /** What the viewport shows, with commas between */
    MPROPERTY(Setting, Preference, Advanced, Tooltip("What the editor's viewport shows: Grid, Sprites, Icons, CameraFrames, Bounds"))
    FString ViewportShown = "Grid,Sprites,Icons,CameraFrames";

    /** How many panes the viewport shows */
    MPROPERTY(Setting, Preference, Advanced, ClampMin(1), ClampMax(4), Tooltip("How many panes the viewport shows: 1, 2 or 4"))
    int32 ViewportPanes = 1;

    /** How fast the perspective view flies, in centimeters per second */
    MPROPERTY(Setting, Preference, ClampMin(1.0f), Units("cm/s"), Tooltip("How fast the editor's perspective view flies"))
    float FlySpeed = 1000.0f;

    /** The configuration of Build and Build & Run Game */
    MPROPERTY(Setting, Preference, Tooltip("The configuration that the editor's Build and Build & Run Game use"))
    EBuildConfiguration BuildConfiguration = EBuildConfiguration::Development;
};
