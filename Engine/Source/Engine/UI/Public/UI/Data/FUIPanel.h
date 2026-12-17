#pragma once

#include "CoreMinimal.h"
#include "UI/Data/FUIPanelDesc.h"
#include "UI/UITypes.h"

struct FUIPanel final
{
    /** A closed panel that InDesc describes */
    explicit FUIPanel(FUIPanelDesc InDesc)
        : Desc(MoveTemp(InDesc))
    {
    }

    /** What the panel is */
    FUIPanelDesc Desc;

    /** True while the panel is open */
    bool bOpen = false;

    /** True once the panel's Create ran */
    bool bCreated = false;

    /** The module that registered the panel, named when another registers the same id */
    FString Module;
};

// The panels of one application, and which of them are open. It remembers the open state
// of panels between runs, also for panels that register after the state was loaded
//
//     FUIPanelDesc Stats("MyGame.Stats", "Stats");
//     Stats.Draw = [this]() { DrawStats(); };
//     Application.GetUI().GetPanels().Register(Stats);
//     Application.GetUI().GetPanels().Unregister("MyGame.Stats");   // in OnShutdown
