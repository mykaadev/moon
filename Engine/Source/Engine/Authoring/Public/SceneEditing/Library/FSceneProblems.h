#pragma once

#include "CoreMinimal.h"
#include "SceneEditing/ScenesTypes.h"
#include "World/MWorld.h"

// Finds entity problems through reflection
class FSceneProblems final
{
public: // Functions
    FSceneProblems() = delete;

    /** The problems of the entities of World, in the order of the entities */
    [[nodiscard]] static TArray<FSceneProblem> Find(
        MWorld& World, const class MComponentRegistry& Types, const class MAssetRegistry& Assets);

private:
    /** True when Property holds a reference or text that can be wrong, or a value with properties of its own */
    [[nodiscard]] static bool CanHaveProblem(const struct FPropertyInfo& Property);

    /** Puts Part before the paths of Problems from First on. Only a problem costs a path */
    static void AddToPaths(TArray<FSceneProblem>& Problems, int32 First, FStringView Part);

    /** Adds the problems of the properties of Struct in Object, their paths starting there */
    static void FindInProperties(MEntity Entity, const struct FStructInfo& Struct, const void* Object,
        const class MAssetRegistry& Assets, TArray<FSceneProblem>& Problems);

    /** Adds the problems of Value, one value of Property, their paths starting there */
    static void FindInValue(MEntity Entity, const struct FPropertyInfo& Property, const void* Value,
        const class MAssetRegistry& Assets, TArray<FSceneProblem>& Problems);
};
