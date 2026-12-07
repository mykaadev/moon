#pragma once

#include "CoreMinimal.h"
#include "Images/Data/FGrayImage.h"
#include "Settings/TSetting.h"
#include "Terrain/TerrainTypes.h"
#include "World/MEntity.h"
#include "World/MSubsystem.h"

// Places the meshes of every Scatter over the terrain under it, as generated children that are
// never saved, so a scene holds a few settings instead of thousands of rocks. Each mesh keeps the
// key of the cell it came from, and placing again only touches the cells whose mesh changed
//
//     MScatter::RegisterComponents(Types);                          // the module does these at startup
//     MScatter::RegisterSubsystem(Types, Settings);
//
// It places on the ground the terrain's subsystem made, holes included, so it runs after it. A
// game places them once, as it starts, before the first physics step. An editor places them
// again whenever a scatter, its terrain, an area or the setting scatter.Density changes
class MScatter final : public MSubsystem
{
public: // Functions
    /** Registers the scatter's component with Types, so scenes save it and Details edits it */
    static void RegisterComponents(class MComponentRegistry& Types);

    /** Registers the setting scatter.Density with Settings, and the subsystem that worlds with a scatter make, in games and editors */
    static void RegisterSubsystem(class MComponentRegistry& Types, class MSettings& Settings);

    /** A subsystem that multiplies every scatter's density by InDensity, or by 1 when it is empty */
    explicit MScatter(TSetting<float> InDensity);

    //~ Begin MSubsystem
    void OnStart(class MWorld& World) override;
    void OnUpdate(class MWorld& World, float DeltaTime) override;
    void OnEditUpdate(class MWorld& World, float DeltaTime) override;
    //~ End MSubsystem

private:
    // One scatter and the hash of what its meshes were placed from
    struct FPlaced final
    {
        /** The scatter's entity */
        MEntity Scatter;

        /** A hash of everything its meshes were placed from; 0 before they are placed */
        uint64 Inputs = 0;

        /** The terrain's ground they were placed on, kept so its address names it in Inputs */
        TSharedPtr<const FGrayImage> Ground{};

        /** The last problem logged, so it is logged once */
        FString Problem{};
    };

    /** Places again the meshes of each scatter of World whose inputs changed, and takes away those of scatters that went */
    void Refresh(class MWorld& World);

    /**
     * Places Placed's meshes again when what they are placed from changed, and adds to OutTouched how many
     * children that made, changed or destroyed; false when nothing was placed
     */
    bool Place(class MWorld& World, FPlaced& Placed, int32& OutTouched);

    /** A hash of everything a scatter's meshes are placed from; never 0, which means not placed */
    [[nodiscard]] static uint64 GetInputsHash(const struct FScatterComponent& Settings, const struct FTerrainComponent& Ground,
        const FTransform& Area, const FGrayImage& Heights, float Scale, TArrayView<const FAreaCapsule> Clear);

    /**
     * Makes Scatter's generated children match Points, placed by Settings with the scatter at Area in the
     * terrain's space: children whose key is gone are destroyed, new keys are made, and kept ones change only
     * where they differ; returns how many it made, changed or destroyed
     */
    static int32 Apply(MEntity Scatter, const struct FScatterComponent& Settings, const FTransform& Area, TArrayView<const FScatterPoint> Points);

    /** Gives the placed Mesh the transform Local, and Kind's mesh and collider; true when anything changed */
    static bool UpdateMesh(MEntity Mesh, const struct FScatterMesh& Kind, const FTransform& Local);

    /** The collider of a placed mesh that collides */
    [[nodiscard]] static struct FCollider3DComponent MakeCollider();

    /** The active terrain whose area holds Scatter's place, or an empty entity */
    [[nodiscard]] static MEntity FindTerrain(class MWorld& World, MEntity Scatter);

    /** Logs Problem for Placed, once while it stays the same */
    static void Report(FPlaced& Placed, FString Problem);

private: // Variables
    /** Multiplies every scatter's density; empty for 1 */
    TSetting<float> Density;

    /** The scatters seen, with what they were placed from */
    TArray<FPlaced> Scatters;

    /** The change list of scatters, terrains and areas, so a game places the meshes of ones added or changed after it starts */
    int32 Watched = IndexNone;
};
