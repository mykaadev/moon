#pragma once

#include "Assets/FAssetsAssetTypes.h"
#include "Assets/TAssetRef.h"
#include "CoreMinimal.h"
#include "Meshes/MeshesTypes.h"

// A 3D model in GPU memory: triangle runs with materials, and its parts
class MStaticMesh final
{
public: // Types
    /** A piece that moves on its own: drawn alone, where an entity that names it is */
    struct FPart final
    {
        /** The number that names it in a frame */
        uint64 Key = 0;

        /** The corners of the box around its full detail, in its own space */
        FVector BoundsMin;
        FVector BoundsMax;
    };

public: // Functions
    /** Gives back its GPU memory and releases its textures */
    ~MStaticMesh();

    MStaticMesh(const MStaticMesh&) = delete;
    MStaticMesh& operator=(const MStaticMesh&) = delete;

    /** The corner of the box around the mesh with the smallest coordinates, in centimeters */
    [[nodiscard]] FVector GetBoundsMin() const { return BoundsMin; }

    /** The corner of the box around the mesh with the largest coordinates, in centimeters */
    [[nodiscard]] FVector GetBoundsMax() const { return BoundsMax; }

    /** How many triangles its full detail has */
    [[nodiscard]] int32 GetTriangleCount() const { return TriangleCount; }

    /** How many levels of detail it has, the full mesh included */
    [[nodiscard]] int32 GetLodCount() const { return LodCount; }

    /** The lamps inside it, in its own space */
    [[nodiscard]] TArrayView<const FMeshLight> GetLights() const { return Lights; }

    /** Its parts, each after the part it hangs from */
    [[nodiscard]] TArrayView<const FPart> GetParts() const { return Parts; }

    /** The part whose key is Key among its parts, or -1 */
    [[nodiscard]] int32 FindPart(uint64 Key) const;

public: // Variables
    /** The most levels of detail a mesh draws, the full mesh included */
    static constexpr int32 MostLods = 8;

private: // Types
    /** A run of triangles and the material it is drawn with */
    struct FSection final
    {
        /** Its indices */
        uint32 FirstIndex = 0;
        uint32 IndexCount = 0;

        /** Its material's slot in the GPU's material buffer */
        uint32 Material = 0;

        /** Its level of detail: 0 for the full mesh */
        int32 Lod = 0;

        /** True when its material cuts out pixels below an alpha cutoff */
        bool bMasked = false;

        /** True when its material shows both sides of each triangle */
        bool bTwoSided = true;

        /** The part it belongs to among the mesh's, or -1 for the body */
        int32 Part = -1;

        /** Its clusters among the mesh's; none when it always draws whole */
        int32 FirstCluster = 0;
        int32 ClusterCount = 0;

        /** How many of them the full mesh has, the most that one view can show */
        int32 MostShown = 0;

        /** Its groups of clusters among the mesh's, and its first block of clusters */
        int32 FirstGroup = 0;
        int32 GroupCount = 0;
        int32 FirstBlock = 0;

        /** The sphere around the spheres of its groups */
        FVector DetailCenter;
        float DetailRadius = 0.0f;

        /** True when it closes a solid with the others of its part and level */
        bool bClosed = false;
    };

private:
    // The renderer creates meshes and fills them; its scenes place their runs
    friend class MRenderer;
    friend class FStaticMeshes;
    friend class MInstanceScene;

    /** An empty mesh */
    explicit MStaticMesh(class MVulkanAssetStore& InStore);

private: // Variables
    /** The store that gives its space back */
    class MVulkanAssetStore* Store = nullptr;

    /** True when its clusters hold every level of detail, so that levels made by hand are left out with them */
    bool bClusterLevels = false;

    /** Where its corners and indices lie among the GPU's mesh pages */
    TUniquePtr<struct FMeshRange> Range;

    /** The runs of triangles */
    TArray<FSection> Sections;

    /** The textures of its materials */
    TArray<TUniquePtr<class MTexture>> Textures;

    /** The image assets its materials name, shared with other meshes */
    TArray<TSharedPtr<class MTexture>> AssetTextures;

    /** The lamps inside it */
    TArray<FMeshLight> Lights;

    /** The pieces that move on their own */
    TArray<FPart> Parts;

    /** The box around it */
    FVector BoundsMin;
    FVector BoundsMax;

    /** Where the grid of a material starts on its body, in its own space */
    FVector GridStart;

    /** How many triangles its full detail has */
    int32 TriangleCount = 0;

    /** How many levels of detail it has */
    int32 LodCount = 1;

    /** How far each level of detail strays from the full mesh, in centimeters */
    TArray<float> LodErrors;
};

// A reference to a mesh holds a Mesh asset
template <>
struct TAssetTypeName<MStaticMesh>
{
    static constexpr FName Name = FAssetsAssetTypes::Mesh;
};
