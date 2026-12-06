#pragma once

#include "Assets/TAssetRef.h"
#include "CoreMinimal.h"
#include "Meshes/MeshesTypes.h"

// A 3D model in GPU memory, ready to draw: its triangles in runs, each with its material. The
// renderer creates meshes; game code gets them from the asset manager
//
//     TResult<TSharedPtr<MStaticMesh>> Rock = Application.GetAssets().LoadMesh(RockId);
class MStaticMesh final
{
public: // Functions
    /** Gives back its GPU memory and releases its textures */
    ~MStaticMesh();

    MStaticMesh(const MStaticMesh&) = delete;
    MStaticMesh& operator=(const MStaticMesh&) = delete;

    /** The corner of the box around the mesh with the smallest coordinates, in centimeters */
    [[nodiscard]] FVector GetBoundsMin() const { return BoundsMin; }

    /** The corner of the box around the mesh with the largest coordinates, in centimeters */
    [[nodiscard]] FVector GetBoundsMax() const { return BoundsMax; }

    /** How many triangles it has */
    [[nodiscard]] int32 GetTriangleCount() const { return TriangleCount; }

    /** The lamps inside it, in its own space */
    [[nodiscard]] TArrayView<const FMeshLight> GetLights() const { return Lights; }

private: // Types
    /** A run of triangles and the material it is drawn with */
    struct FSection final
    {
        /** Its indices */
        uint32 FirstIndex = 0;
        uint32 IndexCount = 0;

        /** Its material's slot in the GPU's material buffer */
        uint32 Material = 0;

        /** True when its material cuts out pixels below an alpha cutoff */
        bool bMasked = false;

        /** True when its material shows both sides of each triangle */
        bool bTwoSided = true;
    };

    /** One level of detail of one run */
    struct FLod final
    {
        /** Its indices */
        uint32 FirstIndex = 0;
        uint32 IndexCount = 0;

        /** How far its surface strays from the full run's at most, in centimeters */
        float Error = 0.0f;
    };

private:
    // The renderer creates meshes and draws them
    friend class MRenderer;

    /** An empty mesh */
    explicit MStaticMesh(class MVulkanDevice& InDevice);

private: // Variables
    /** The device that gives its space back */
    class MVulkanDevice* Device = nullptr;

    /** Where its corners and indices lie among the GPU's mesh pages */
    TUniquePtr<struct FMeshRange> Range;

    /** The runs of triangles */
    TArray<FSection> Sections;

    /** How many levels of detail each run has, the full one included */
    int32 LodCount = 1;

    /** Each run's levels of detail, the full one first: the run's levels side by side, in the order of the runs */
    TArray<FLod> Lods;

    /** The scene its levels of detail were last added to, and where they start among that scene's, so each scene holds them once */
    mutable uint64 LodScene = 0;
    mutable int32 LodSceneFirst = 0;

    /** The textures of its materials */
    TArray<TUniquePtr<class MTexture>> Textures;

    /** The image assets its materials name, shared with other meshes */
    TArray<TSharedPtr<class MTexture>> AssetTextures;

    /** The lamps inside it */
    TArray<FMeshLight> Lights;

    /** The box around it */
    FVector BoundsMin;
    FVector BoundsMax;

    /** How many triangles it has */
    int32 TriangleCount = 0;
};

// A reference to a mesh holds a Mesh asset
template <>
struct TAssetTypeName<MStaticMesh>
{
    static constexpr FStringView Name = "Mesh";
};
