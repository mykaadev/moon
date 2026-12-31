#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Types/RenderingTypes.h"

// A view mode: a whole way of drawing the scene, with its names, look and legend
struct FRenderViewDesc final
{
    /** A view mode without a name yet */
    FRenderViewDesc() = default;

    /** A view mode with its name, its name in menus and how it draws the scene */
    FRenderViewDesc(FName InName, FStringView InLabel, const FViewLook& InLook = FViewLook())
        : Name(InName),
          Label(InLabel),
          Look(InLook)
    {
    }

    /** The name that the console's show uses */
    FName Name;

    /** The name in menus and the legend's title */
    FString Label;

    /** How it draws the scene */
    FViewLook Look;

    /** The legend's name for each color of the look's ramp; none when the mode builds its legend otherwise */
    TArrayView<const FStringView> Labels = {};

    /** Whether the legend ends with the color of pixels the ramp has no color for */
    bool bNoValue = false;
};
