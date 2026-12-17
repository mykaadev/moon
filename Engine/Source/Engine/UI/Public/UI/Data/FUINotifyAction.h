#pragma once

#include "CoreMinimal.h"

// The button of a notice, such as Keep or Open Folder
//
//     FUINotifyAction Action;
//     Action.Label = "Open Folder";
//     Action.Run = [Folder]() { (void)FPlatformShell::OpenFile(Folder); };
//     UI.Notify(EUINotify::Info, "Built the game.", MoveTemp(Action));
struct FUINotifyAction final
{
    /** What the button says; empty for a notice without one */
    FString Label;

    /** What a click does, after which the notice goes */
    TFunction<void()> Run;
};
