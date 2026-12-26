#pragma once

#include "Authoring/SceneEditing/Types/ScenesTypes.h"
#include "Core/CoreMinimal.h"
#include "World/Objects/MWorld.h"

// Finds entity problems through reflection
class LSceneProblemsLibrary final
{
public: // Functions
    LSceneProblemsLibrary() = delete;

    /** The problems of the entities of World, in the order of the entities */
    [[nodiscard]] static TArray<FSceneProblem> Find(
        MWorld& World, const class MComponentRegistry& Types, const class MAssetRegistry& Assets);

private: // Functions
    /** Gives each problem of Problems that has a fix the command for it, for one walk over the names of the world */
    static void AddFixLines(TArray<FSceneProblem>& Problems);

    /** True when Property holds a reference or text that can be wrong, or a value with properties of its own */
    [[nodiscard]] static bool CanHaveProblem(const struct FPropertyInfo& Property);

    /** Puts Part before the paths of Problems from First on. Only a problem costs a path */
    static void AddToPaths(TArray<FSceneProblem>& Problems, int32 First, FStringView Part);

    /** Adds the problems of the properties of Struct in Object, their paths starting there */
    static void FindInProperties(FEntity Entity, const struct FStructInfo& Struct, const void* Object,
        const class MAssetRegistry& Assets, TArray<FSceneProblem>& Problems);

    /** Adds the problems of Value, one value of Property, their paths starting there */
    static void FindInValue(FEntity Entity, const struct FPropertyInfo& Property, const void* Value,
        const class MAssetRegistry& Assets, TArray<FSceneProblem>& Problems);

private: // Variables
    /** The fix that sets a value back to its default */
    static constexpr FStringView ClearLabel = "Clear";

    /** The fix of a sprite without a transform */
    static constexpr FStringView AddTransformLabel = "Add Transform";
};
