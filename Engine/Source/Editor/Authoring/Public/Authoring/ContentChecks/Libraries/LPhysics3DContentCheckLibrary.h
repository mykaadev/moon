#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "World/Types/FEntity.h"

// Checks project content against 3D physics, so bad meshes and height maps fail a test
class LPhysics3DContentCheckLibrary final
{
public: // Functions
    LPhysics3DContentCheckLibrary() = delete;

    /** Checks every mesh and height map under Path; returns the count, or every problem found */
    [[nodiscard]] static TResult<int32> CheckFolder(
        FStringView Path, const class MAssetTypeRegistry& AssetTypes, const class MComponentRegistry& Types,
        class MJobSystem* Jobs = nullptr);

private: // Types
    /** A mesh being checked: a static body, a dynamic copy and a ball */
    struct FMeshCheck
    {
        /** The mesh's file, which names it in the problems */
        FString Name;

        /** The static body and the dynamic copy; no copy for a flat card */
        FEntity Static;
        FEntity Dynamic;

        /** The top and bottom of the static body's bounds at their middle */
        FVector Top;
        FVector Bottom;

        /** The ball dropped on the static body; none when the ray meets nothing */
        FEntity Ball;

        /** True once the ball touched the static body */
        bool bTouched = false;
    };

private: // Functions
    /** Checks every mesh of Assets in one world, adding to Problems; returns how many it checked */
    static int32 CheckMeshes(
        const class MAssetRegistry& Assets, class MAssetLoader& Loader, class MJobSystem* Jobs, FString& Problems);

    /** Places mesh Id in World at InOutCursor, then moves the cursor */
    [[nodiscard]] static FMeshCheck PlaceMesh(
        class MWorld& World, const FString& Name, FAssetId Id, const struct FMeshData& Mesh, float& InOutCursor);

    /** The collider of a ball of Radius, in centimeters */
    [[nodiscard]] static struct CCollider3DComponent MakeBall(float Radius);

    /** Drops a ball on each static body's middle, steps World and records which balls touched */
    static void DropBalls(class MWorld& World, const class SPhysics3DSubsystem& Physics, TArray<FMeshCheck>& Checks);

    /** Adds a line to Problems for each thing wrong with Check's bodies after the steps */
    static void ReportMeshCheck(const class SPhysics3DSubsystem& Physics, const FMeshCheck& Check, FString& Problems);

    /** Checks each height map a collider names, once, adding to Problems; returns how many */
    static int32 CheckHeightFields(const class MAssetRegistry& Assets, const class MComponentRegistry& Types,
        class MAssetLoader& Loader, FString& Problems);

    /** Checks the height field Placed at Place, named Name in Problems */
    static void CheckHeightField(const struct CCollider3DComponent& Placed, const FTransform& Place, FStringView Name,
        class MAssetLoader& Loader, FString& Problems);

    /** Takes Steps fixed steps of World */
    static void Step(class MWorld& World, int32 Steps);

    /** True when every number of Transform is finite */
    [[nodiscard]] static bool IsFinite(const FTransform& Transform);

    /** True when every number of Vector is finite */
    [[nodiscard]] static bool IsFinite(const FVector& Vector);
};
