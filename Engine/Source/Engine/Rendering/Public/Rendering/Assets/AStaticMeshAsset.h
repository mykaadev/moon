#pragma once

#include "Assets/Meshes/Types/FMeshCornerLevel.h"
#include "Assets/Meshes/Types/MeshesTypes.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Assets/Types/TAssetRef.h"
#include "Core/CoreMinimal.h"

// A 3D model in GPU memory: triangle runs with materials, and its parts
class AStaticMeshAsset final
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
    ~AStaticMeshAsset();

    AStaticMeshAsset(const AStaticMeshAsset&) = delete;
    AStaticMeshAsset& operator=(const AStaticMeshAsset&) = delete;

    /** True when it has triangles and all of them are water */
    [[nodiscard]] bool IsWater() const;

    /** The corner of the box around the mesh with the smallest coordinates, in centimeters */
    [[nodiscard]] FVector GetBoundsMin() const { return BoundsMin; }

    /** The corner of the box around the mesh with the largest coordinates, in centimeters */
    [[nodiscard]] FVector GetBoundsMax() const { return BoundsMax; }

    /** The lamps inside it, in its own space */
    [[nodiscard]] TArrayView<const FMeshLight> GetLights() const { return Lights; }

    /** Its parts, each after the part it hangs from */
    [[nodiscard]] TArrayView<const FPart> GetParts() const { return Parts; }

    /** The part whose key is Key among its parts, or -1 */
    [[nodiscard]] int32 FindPart(uint64 Key) const;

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

        /** What its material is made of */
        EMaterialKind Kind = EMaterialKind::Solid;

        /** How the wind moves it */
        FWindSway Wind;

        /** True when its material shows both sides of each triangle */
        bool bTwoSided = true;

        /** The part it belongs to among the mesh's, or -1 for the body */
        int32 Part = -1;

        /** Its clusters among the mesh's */
        int32 FirstCluster = 0;
        int32 ClusterCount = 0;

        /** How many of them are the finest, the most that one view can show */
        int32 MostShown = 0;

        /** The indices of its simplest clusters, when they lie in a row; no count otherwise */
        uint32 FirstSimplest = 0;
        uint32 SimplestCount = 0;

        /** Its groups of clusters among the mesh's, and its first block of clusters */
        int32 FirstGroup = 0;
        int32 GroupCount = 0;
        int32 FirstBlock = 0;

        /** The sphere around the spheres of its groups */
        FVector DetailCenter;
        float DetailRadius = 0.0f;

        /** True when it closes a solid with the others of its part */
        bool bClosed = false;
    };

private:
    // The renderer creates meshes and fills them; its scenes place their runs
    friend class MRenderer;
    friend class LStaticMeshesLibrary;
    friend class MInstanceScene;

    /** An empty mesh */
    explicit AStaticMeshAsset(class MVulkanAssetStore& InStore);

private: // Variables
    /** The store that gives its space back */
    class MVulkanAssetStore* Store = nullptr;

    /** Where its corners and indices lie among the GPU's mesh pages, shared with meshes of the same triangles */
    TSharedPtr<const struct FMeshRange> Range;

    /** Where its materials lie in the GPU's material buffer */
    TUniquePtr<struct FMaterialRange> Materials;

    /** The runs of triangles */
    TArray<FSection> Sections;

    /** The textures of its materials */
    TArray<TUniquePtr<class ATextureAsset>> Textures;

    /** The image assets its materials name, shared with other meshes */
    TArray<TSharedPtr<class ATextureAsset>> AssetTextures;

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

    /** How many corners it has, and how many bones move them */
    int32 CornerCount = 0;
    int32 BoneCount = 0;

    /** How few corners are enough for views that allow an error, for its copies that follow a pose: from all of them on */
    TArray<FMeshCornerLevel> CornerLevels;

    /** For a copy whose corners follow a pose: the mesh at rest, whose materials it draws with */
    TSharedPtr<const AStaticMeshAsset> Rest;

    /** True when a mesh that follows a pose gets simpler far away, as the one at rest does */
    bool bPosedLevels = false;

    /** Which of the rest mesh's CornerLevels a mesh that follows a pose has corners for */
    int32 CornerLevel = 0;
};

// A reference to a mesh holds a Mesh asset
template <>
struct TAssetTypeName<AStaticMeshAsset>
{
    static constexpr FName Name = FAssetsAssetTypes::Mesh;
};
