#pragma once

#include "Core/CoreMinimal.h"
#include "McpEditor/Assistants/Types/EAssistantStep.h"

// One command of what an AI program asked for
struct FAssistantStep final
{
    /** The command with its inputs, as it would be typed */
    FString Line;

    /** How far it is */
    EAssistantStep State = EAssistantStep::Waiting;
};
