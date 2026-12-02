#pragma once

#include "CoreMinimal.h"

// Something wrong with an entity of a scene, and the command that fixes it
struct FSceneProblem final
{
    /** The entity */
    MEntity Entity;

    /** The property or component it is about, such as "Sprite.Texture" */
    FString Path;

    /** What is wrong, for people */
    FString Message;

    /** The label of the fix, such as "Clear", or empty when there is none */
    FString FixLabel{};

    /** The command line that fixes it */
    FString FixLine{};
};
