#pragma once

#include "CoreMinimal.h"
#include "Rendering/RenderingTypes.h"

// A view mode: a whole way of drawing the scene, its names, the shader output it draws with and the colors it draws in
struct FRenderViewDesc final
{
    /** A view mode without a name yet */
    FRenderViewDesc() = default;

    /** A view mode with its name, its name in menus and what the shaders draw */
    FRenderViewDesc(FName InName, FStringView InLabel, ESceneViewMode InOutput)
        : Name(InName)
        , Label(InLabel)
        , Output(InOutput)
    {
    }

    /** The name that the console's show uses */
    FName Name;

    /** The name in menus and the legend's title */
    FString Label;

    /** What the shaders draw */
    ESceneViewMode Output = ESceneViewMode::Lit;

    /** The colors the shaders draw with, in display space; none for a mode without a ramp */
    TArrayView<const FColor> Ramp = {};

    /** The legend's name for each color; none when the mode builds its legend otherwise */
    TArrayView<const FStringView> Labels = {};

    /** Whether the legend ends with the color of pixels the ramp has no color for */
    bool bNoValue = false;
};
