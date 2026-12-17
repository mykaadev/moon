#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "World/MEntity.h"

// Checks a project's content against the 3D physics, so a mesh or a height map that would
// break the physics is found by a test, not in a game
//
//     const TResult<int32> Checked = FPhysics3DContentCheck::CheckFolder(ContentDirectory, AssetTypes, Types);
//     CHECK(Checked.IsOk());    // else Checked.GetError().Message lists every problem
class FPhysics3DContentCheck final
{
public: // Functions
    FPhysics3DContentCheck() = delete;

    /**
     * Checks every mesh and height map of the content folder Path. Each mesh becomes a static
     * body and a dynamic copy beside it: both need shapes, the copy a mass, and every number
     * must stay finite; a ball dropped where a ray down the static body's middle meets it must
     * touch it. A flat card, which makes no hull, gets no dynamic copy. Each height map that
     * a Collider 3D of a scene or a prefab names becomes that field, with a ball dropped on its
     * middle that must still lie on it, within its height range, once it lands. AssetTypes are the asset types to read; Types must know the components of the scenes
     * and prefabs; Jobs, when set, reads and builds on its threads. Returns how many meshes and
     * height maps it checked, or every problem it found, one per line
     */
    [[nodiscard]] static TResult<int32> CheckFolder(
        FStringView Path, const class MAssetTypes& AssetTypes, const class MComponentRegistry& Types,
        class MJobSystem* Jobs = nullptr);

private: // Types
    /** A mesh being checked: a static body of it, a dynamic copy beside it, and a ball dropped on the static body */
    struct FMeshCheck
    {
        /** The mesh's file, which names it in the problems */
        FString Name;

        /** The static body and the dynamic copy; no copy for a flat card */
        MEntity Static;
        MEntity Dynamic;

        /** The top and bottom of the static body's bounds at their middle, which a ray down between them meets */
        FVector Top;
        FVector Bottom;

        /** The ball dropped on the static body; none when the ray meets nothing */
        MEntity Ball;

        /** True once the ball touched the static body */
        bool bTouched = false;
    };

private: // Functions
    /** Checks every mesh of Assets in one world, adding a line to Problems for each problem; returns how many meshes it checked */
    static int32 CheckMeshes(
        const class MAssetRegistry& Assets, class MAssetLoader& Loader, class MJobSystem* Jobs, FString& Problems);

    /** Places the mesh Id, named Name, of bounds Mesh's, in World at InOutCursor along X, static, with a dynamic copy beside it unless it is flat; moves the cursor past it */
    [[nodiscard]] static FMeshCheck PlaceMesh(
        class MWorld& World, const FString& Name, FAssetId Id, const struct FMeshData& Mesh, float& InOutCursor);

    /** The collider of a ball of Radius, in centimeters */
    [[nodiscard]] static struct FCollider3DComponent MakeBall(float Radius);

    /** Drops a ball on each of Checks' static bodies where a ray down its middle meets it, steps World, and records which balls touched */
    static void DropBalls(class MWorld& World, const class MPhysics3D& Physics, TArray<FMeshCheck>& Checks);

    /** Adds a line to Problems for each thing wrong with Check's bodies after the steps */
    static void ReportMeshCheck(const class MPhysics3D& Physics, const FMeshCheck& Check, FString& Problems);

    /** Checks each height map that a collider of a scene or a prefab of Assets names, once, adding a line to Problems for each problem; returns how many it checked */
    static int32 CheckHeightFields(const class MAssetRegistry& Assets, const class MComponentRegistry& Types,
        class MAssetLoader& Loader, FString& Problems);

    /** Checks the height field Placed at Place, named Name in Problems, with a ball dropped on its middle */
    static void CheckHeightField(const struct FCollider3DComponent& Placed, const FTransform& Place, FStringView Name,
        class MAssetLoader& Loader, FString& Problems);

    /** Takes Steps fixed steps of World */
    static void Step(class MWorld& World, int32 Steps);

    /** True when every number of Transform is finite */
    [[nodiscard]] static bool IsFinite(const FTransform& Transform);

    /** True when every number of Vector is finite */
    [[nodiscard]] static bool IsFinite(const FVector& Vector);
};
