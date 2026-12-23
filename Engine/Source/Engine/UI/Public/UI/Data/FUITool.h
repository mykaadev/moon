#pragma once

#include "CoreMinimal.h"
#include "Style/StyleNames.h"

// One of the square buttons of SUI::Tools: an icon alone, whose name shows under the mouse
struct FUITool final
{
    /** A tool without an icon yet */
    FUITool() = default;

    /** A tool named InName with InDrawing as its icon; bInOn while it is chosen */
    FUITool(FStringView InName, FStringView InDescription, FStringView InDrawing, bool bInOn = false)
        : Name(InName)
        , Description(InDescription)
        , Drawing(InDrawing)
        , bOn(bInOn)
    {
    }

    /** The same with one of the UI's own icons */
    FUITool(FStringView InName, FStringView InDescription, EUIIcon InIcon, bool bInOn = false)
        : Name(InName)
        , Description(InDescription)
        , Icon(InIcon)
        , bOn(bInOn)
    {
    }

    /** Its name, and what it does */
    FString Name;
    FString Description;

    /** The lines of its icon, as FUIDrawings reads them; empty for Icon */
    FString Drawing;

    /** One of the UI's own icons, when Drawing is empty */
    EUIIcon Icon = EUIIcon::None;

    /** True while it is chosen */
    bool bOn = false;

    /** False when it cannot be used now */
    bool bEnabled = true;
};
