#pragma once

#include "CoreMinimal.h"
#include "Strings/FName.h"

// The groups panels are listed under in the Window menu. Every module that registers a panel names
// its group from here, so a group is spelled once
struct FUIPanelGroups final
{
    /** The group of a panel that names none */
    static constexpr FName General = FName("General");

    /** The group of the developer panels, such as Stats and the Output Log */
    static constexpr FName Debug = FName("Debug");

    /** The group of the scene tools of an editor */
    static constexpr FName Scene = FName("Scene");

    /** The group of the asset tools of an editor */
    static constexpr FName Assets = FName("Assets");

    /** The group of an editor's own windows, such as its settings */
    static constexpr FName Editor = FName("Editor");
};
