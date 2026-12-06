#pragma once

#include "Assets/TAssetRef.h"
#include "CoreMinimal.h"
#include "Math/FLinearColor.h"
#include "Math/FMatrix44.h"

// A 3D model in GPU memory, ready to draw: its triangles in runs, each with its material, and
// the pieces that move on their own, its parts. The renderer creates meshes; game code gets them
// from the asset manager
//
//     TResult<TSharedPtr<MStaticMesh>> Rock = Application.GetAssets().LoadMesh(RockId);
//     const int32 Dish = Antenna->FindPart(FMeshes::GetPartKey("PART_Dish"));
class MStaticMesh final
{
public: // Types
    /** A piece that moves on its own: drawn alone, where an entity that names it is */
    struct FPart final
    {
        /** The number that names it in a frame */
        uint64 Key = 0;

        /** Its name, such as PART_Dish */
        FString Name{};

        /** Where the part sits in the mesh's space at rest */
        FTransform Rest{};

        /** Moves a point from the mesh's space into the part's own, as the part sits at rest */
        FMatrix44 RestInverse = FMatrix44::Identity();

        /** The corner of the box around its full detail with the smallest coordinates, in the mesh's space */
        FVector BoundsMin{};

        /** The corner of the box around its full detail with the largest coordinates, in the mesh's space */
        FVector BoundsMax{};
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

    /** How many triangles it has */
    [[nodiscard]] int32 GetTriangleCount() const { return TriangleCount; }

    /** Its parts, each after the part it hangs from */
    [[nodiscard]] TArrayView<const FPart> GetParts() const { return Parts; }

    /** The part whose key is Key among its parts, or -1 */
    [[nodiscard]] int32 FindPart(uint64 Key) const;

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

        /** The part it belongs to among the mesh's, or -1 for the body */
        int32 Part = -1;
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

    /** The textures of its materials */
    TArray<TUniquePtr<class MTexture>> Textures;

    /** The pieces that move on their own */
    TArray<FPart> Parts;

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
