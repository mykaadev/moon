#pragma once

#include "Core/CoreMinimal.h"
#include "UI/Types/FUIPanelDesc.h"
#include "UI/Types/UITypes.h"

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

// The panels of one application and which are open
