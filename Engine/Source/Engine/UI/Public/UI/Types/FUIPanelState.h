#pragma once

#include "Core/CoreMinimal.h"
#include "UI/Types/UITypes.h"

struct FUIPanelState final
{
    /** Ids of open panels, sorted */
    TArray<FString> Open;

    /** Ids of closed panels, sorted */
    TArray<FString> Closed;
};

// A registered panel and whether it is open
