#pragma once

#include "Core/CoreMinimal.h"
#include "McpEditor/Assistants/Types/FAssistantStep.h"

// One thing that an AI program asked for, and what it got
struct FAssistantCall final
{
    /** The time of day, such as 14:05:09 */
    FString Time;

    /** The name of the AI program, or empty when it told none */
    FString Client;

    /** What it asked for, such as "entity.list, property.get", or the title that it gave a change */
    FString Request;

    /** The commands of the request, in order; empty when it only looked for commands */
    TArray<FAssistantStep> Steps;

    /** The answer, as the AI program reads it */
    FString Answer;

    /** The pictures that go with the answer, each a PNG file as Base64 */
    TArray<FString> Pictures;

    /** How long it took, in seconds */
    double Seconds = 0.0;

    /** When each undo step was made that it left in the history, as FTransactionInfo::Time tells it */
    TArray<double> UndoTimes;

    /** True when it asked to change something, false when it only looked */
    bool bChanges = false;

    /** False when a command failed or was refused, or the request was stopped */
    bool bWorked = true;

    /** True when it was stopped before its end */
    bool bStopped = false;
};
