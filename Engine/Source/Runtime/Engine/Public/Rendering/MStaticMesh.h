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

    /** How many triangles its full detail has */
    [[nodiscard]] int32 GetTriangleCount() const { return TriangleCount; }

    /** How many levels of detail it has, the full mesh included */
    [[nodiscard]] int32 GetLodCount() const { return LodCount; }

    /**
     * The level of detail to draw for a mesh whose bounding sphere spans ScreenSize of the view's
     * height (1 fills it). Each level halves the size it is drawn below: level 1 below 0.25, level
     * 2 below 0.125, and so on. A Bias of 1 picks each level at twice the size, -1 at half
     */
    [[nodiscard]] static int32 ChooseLod(float ScreenSize, float Bias, int32 LodCount);

    /** The lamps inside it, in its own space */
    [[nodiscard]] TArrayView<const FMeshLight> GetLights() const { return Lights; }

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
    };

private:
    // The renderer creates meshes; its scenes place their runs
    friend class MRenderer;
    friend class MInstanceScene;

    /** An empty mesh */
    explicit MStaticMesh(class MVulkanDevice& InDevice);

private: // Variables
    /** The device that gives its space back */
    class MVulkanDevice* Device = nullptr;

    /** Where its corners and indices lie among the GPU's mesh pages */
    TUniquePtr<struct FMeshRange> Range;

    /** The runs of triangles */
    TArray<FSection> Sections;

    /** The textures of its materials */
    TArray<TUniquePtr<class MTexture>> Textures;

    /** The lamps inside it */
    TArray<FMeshLight> Lights;

    /** The box around it */
    FVector BoundsMin;
    FVector BoundsMax;

    /** How many triangles its full detail has */
    int32 TriangleCount = 0;

    /** How many levels of detail it has */
    int32 LodCount = 1;
};

// A reference to a mesh holds a Mesh asset
template <>
struct TAssetTypeName<MStaticMesh>
{
    static constexpr FStringView Name = "Mesh";
};
