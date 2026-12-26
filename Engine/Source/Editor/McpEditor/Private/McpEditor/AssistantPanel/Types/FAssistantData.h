#pragma once

#include "Core/CoreMinimal.h"
#include "McpEditor/Assistants/Objects/MAssistantWork.h"
#include "McpEditor/Assistants/Types/EAssistantAccess.h"
#include "McpEditor/Assistants/Types/FAssistantCall.h"

// What the AI Assistants window knows: what programs may do, what one asks for now and what they asked for before
struct FAssistantData final
{
    /** Nothing asked for yet in the project whose content is in InContentDirectory */
    explicit FAssistantData(FString InContentDirectory)
        : ContentDirectory(MoveTemp(InContentDirectory))
    {
    }

    /** The content folder of the project */
    FString ContentDirectory;

    /** What AI programs may do */
    EAssistantAccess Access = EAssistantAccess::Off;

    /** What a program asked for and still waits for, or null */
    TUniquePtr<MAssistantWork> Work;

    /** What was asked for, the oldest first */
    TArray<FAssistantCall> Calls;

    /** The call whose answer shows, or IndexNone */
    int32 OpenCall = IndexNone;
};
