#pragma once

#include "CoreMinimal.h"
#include "SceneEditing/ScenesTypes.h"
#include "World/MWorld.h"

// Finds the problems of the entities of a world, through reflection, so every registered
// component is checked, a game's own too:
//
// - an asset id that no asset of the project has, such as a deleted texture;
// - an entity reference whose entity is not in the world;
// - a sprite on an entity without a transform, which is never drawn.
//
//     const TArray<FSceneProblem> Problems = FSceneProblems::Find(World, Types, Assets);
class FSceneProblems final
{
public: // Functions
    FSceneProblems() = delete;

    /** The problems of the entities of World, in the order of the entities */
    [[nodiscard]] static TArray<FSceneProblem> Find(
        MWorld& World, const class MComponentRegistry& Types, const class MAssetRegistry& Assets);

private:
    /** Adds the problems of the properties of Struct in Object, their paths after Prefix */
    static void FindInProperties(MEntity Entity, const struct FStructInfo& Struct, const void* Object,
        FStringView Prefix, const class MAssetRegistry& Assets, TArray<FSceneProblem>& Problems);

    /** Adds the problems of Value, one value of Property at Path: a struct's properties and a list's elements too */
    static void FindInValue(MEntity Entity, const struct FPropertyInfo& Property, const void* Value, FStringView Path,
        const class MAssetRegistry& Assets, TArray<FSceneProblem>& Problems);
};
