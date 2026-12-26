#pragma once

#include "Core/CoreMinimal.h"
#include "World/Types/FEntity.h"

// What type of file a document is
enum class EDocumentType : uint8
{
    Scene,  // A level, with its World Settings
    Prefab, // Entities that scenes place as instances
};

// Something wrong with an entity of a scene, and the command that fixes it
struct FSceneProblem final
{
    /** The entity */
    FEntity Entity;

    /** The property or component it is about, such as "Sprite.Texture" */
    FString Path;

    /** What is wrong, for people */
    FString Message;

    /** The label of the fix, such as "Clear", or empty when there is none */
    FString FixLabel;

    /** The command line that fixes it */
    FString FixLine;
};
