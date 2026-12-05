#pragma once

#include "CoreMinimal.h"
#include "Physics3D/Components/Physics3DComponents.h"

// Checks a project's content against the 3D physics, so a mesh or a height map that would
// break the physics is found by a test, not in a game
//
//     const TResult<int32> Checked = FPhysics3DContentCheck::CheckFolder(ContentDirectory, Types);
//     CHECK(Checked.IsOk());    // else Checked.GetError().Message lists every problem
class FPhysics3DContentCheck final
{
public: // Functions
    FPhysics3DContentCheck() = delete;

    /**
     * Checks every mesh and height map of the content folder Path. Each mesh becomes a static
     * body and a dynamic one dropped on it: both need shapes, the dynamic one a mass, and 60
     * steps must leave every number finite. Each height map that a Collider 3D of a scene or a
     * prefab names becomes that field, with a ball dropped on its middle that must still lie on
     * it, within its height range, 120 steps later. Types must know the components of the scenes
     * and prefabs; Jobs, when set, reads and builds on its threads. Returns how many meshes and
     * height maps it checked, or every problem it found, one per line
     */
    [[nodiscard]] static TResult<int32> CheckFolder(FStringView Path, const class MComponentRegistry& Types, class MJobSystem* Jobs = nullptr);

private: // Functions
    /** Checks every mesh of Assets in one world, adding a line to Problems for each problem; returns how many meshes it checked */
    static int32 CheckMeshes(const class MAssetRegistry& Assets, class MAssetLoader& Loader, class MJobSystem* Jobs, FString& Problems);

    /** Checks each height map that a collider of a scene or a prefab of Assets names, once, adding a line to Problems for each problem; returns how many it checked */
    static int32 CheckHeightFields(const class MAssetRegistry& Assets, const class MComponentRegistry& Types, class MAssetLoader& Loader, FString& Problems);

    /** Checks the height field Collider placed at Place, named Name in Problems, with a ball dropped on its middle */
    static void CheckHeightField(const FCollider3DComponent& Collider, const FTransform& Place, FStringView Name, class MAssetLoader& Loader, FString& Problems);

    /** Takes Steps fixed steps of World */
    static void Step(class MWorld& World, int32 Steps);

    /** True when every number of Transform is finite */
    [[nodiscard]] static bool IsFinite(const FTransform& Transform);

    /** True when every number of Vector is finite */
    [[nodiscard]] static bool IsFinite(const FVector& Vector);
};
