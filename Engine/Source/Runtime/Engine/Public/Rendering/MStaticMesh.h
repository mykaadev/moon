#pragma once

#include "Assets/TAssetRef.h"
#include "CoreMinimal.h"
#include "Math/FLinearColor.h"

// A 3D model in GPU memory, ready to draw: its triangles in runs, each with its material. The
// renderer creates meshes; game code gets them from the asset manager
//
//     TResult<TSharedPtr<MStaticMesh>> Rock = Application.GetAssets().LoadMesh(RockId);
class MStaticMesh final
{
public: // Functions
    /** Releases the GPU buffers and textures */
    ~MStaticMesh();

    MStaticMesh(const MStaticMesh&) = delete;
    MStaticMesh& operator=(const MStaticMesh&) = delete;

    /** The corner of the box around the mesh with the smallest coordinates, in centimeters */
    [[nodiscard]] FVector GetBoundsMin() const { return BoundsMin; }

    /** The corner of the box around the mesh with the largest coordinates, in centimeters */
    [[nodiscard]] FVector GetBoundsMax() const { return BoundsMax; }

    /** How many triangles it has */
    [[nodiscard]] int32 GetTriangleCount() const { return TriangleCount; }

private: // Types
    /** A run of triangles and how its surface looks */
    struct FSection final
    {
        /** Its indices */
        uint32 FirstIndex = 0;
        uint32 IndexCount = 0;

        /** Linear base color */
        FLinearColor BaseColor{1.0f, 1.0f, 1.0f, 1.0f};

        /** Light it gives off, in nits */
        FLinearColor Emissive{0.0f, 0.0f, 0.0f, 0.0f};

        /** 0 for non-metals, 1 for metals */
        float Metallic = 0.0f;

        /** 0 for a mirror, 1 for chalk */
        float Roughness = 0.5f;

        /** The base color texture among the mesh's, or -1 */
        int32 Texture = -1;
    };

private:
    // The renderer creates meshes and draws them
    friend class MRenderer;

    /** An empty mesh */
    explicit MStaticMesh(class MVulkanDevice& InDevice);

private: // Variables
    /** The device that releases the buffers */
    class MVulkanDevice* Device = nullptr;

    /** The corners and the indices */
    TUniquePtr<struct FVulkanBuffer> Vertices;
    TUniquePtr<struct FVulkanBuffer> Indices;

    /** The runs of triangles */
    TArray<FSection> Sections;

    /** The textures of its materials */
    TArray<TUniquePtr<class MTexture>> Textures;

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
