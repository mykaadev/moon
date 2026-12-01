#pragma once

#include "CoreMinimal.h"
#include "World/World.h"

// Something wrong with an entity of a level, and the command that fixes it
struct FLevelProblem final
{
    /** The entity */
    FEntity Entity;

    /** The property or component it is about, such as "Sprite.Texture" */
    FString Path;

    /** What is wrong, for people */
    FString Message;

    /** The label of the fix, such as "Clear", or empty when there is none */
    FString FixLabel{};

    /** The command line that fixes it */
    FString FixLine{};
};

// Finds the problems of the entities of a world, through reflection, so every registered
// component is checked, a game's own too:
//
// - an asset id that no asset of the project has, such as a deleted texture;
// - an entity reference whose entity is not in the world;
// - a sprite on an entity without a transform, which is never drawn.
//
//     const TArray<FLevelProblem> Problems = FLevelProblems::Find(World, Types, Assets);
class FLevelProblems final
{
public: // Functions
    FLevelProblems() = delete;

    /** The problems of the entities of World, in the order of the entities */
    [[nodiscard]] static TArray<FLevelProblem> Find(MWorld& World, const class MComponentRegistry& Types, const class MAssetRegistry& Assets);

private:
    /** Adds the problems of the properties of Struct in Object, their paths after Prefix */
    static void FindInProperties(FEntity Entity, const struct FStructInfo& Struct, const void* Object, FStringView Prefix, const class MAssetRegistry& Assets, TArray<FLevelProblem>& Problems);
};
