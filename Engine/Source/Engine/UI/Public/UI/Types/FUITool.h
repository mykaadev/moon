#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Style/Types/FUIIcon.h"

// One of the square buttons of LUILibrary::Tools: an icon alone, whose name shows under the mouse
struct FUITool final
{
    /** A tool without an icon yet */
    FUITool() = default;

    /** A tool named InName with the icon InIcon; bInOn while it is chosen */
    FUITool(FStringView InName, FStringView InDescription, FUIIcon InIcon, bool bInOn = false)
        : Name(InName)
        , Description(InDescription)
        , Icon(InIcon)
        , bOn(bInOn)
    {
    }

    /** Its name, and what it does */
    FString Name;
    FString Description;

    /** Its icon */
    FUIIcon Icon;

    /** True while it is chosen */
    bool bOn = false;

    /** False when it cannot be used now */
    bool bEnabled = true;
};
