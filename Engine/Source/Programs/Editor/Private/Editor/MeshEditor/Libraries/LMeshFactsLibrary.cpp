#include "Editor/MeshEditor/Libraries/LMeshFactsLibrary.h"

#include "Editor/Common/Libraries/LEditorTextLibrary.h"
#include "EditorFramework/AssetEditors/Types/AssetEditorsTypes.h"

// The sizes of a mesh's longest side that need no question, in centimeters: 2 cm to 100 m
static constexpr float SmallestUsual = 2.0f;
static constexpr float LargestUsual = 10000.0f;

// Each collision shape's name, alone and many, in the order of its types
static constexpr FStringView ShapeNames[] = {"box", "sphere", "capsule", "hull"};
static constexpr FStringView ShapePluralNames[] = {"boxes", "spheres", "capsules", "hulls"};
static constexpr int32 ShapeTypes = GetArrayCount(ShapeNames);
static_assert(GetArrayCount(ShapePluralNames) == ShapeTypes && static_cast<int32>(EMeshCollisionShape::Hull) == ShapeTypes - 1);

void LMeshFactsLibrary::AddFacts(TArray<FAssetFactSectionView>& Sections, const FMeshData& Mesh)
{
    // Geometry: the full mesh's counts and size
    const FVector Size = Mesh.BoundsMax - Mesh.BoundsMin;
    FAssetFactSectionView Geometry = FAssetFactSectionView("Geometry");
    Geometry.AddFact("Triangles", FString::GroupDigits(LEditorTextLibrary::CountTriangles(Mesh)));
    Geometry.AddFact("Clusters", FString::GroupDigits(Mesh.Clusters.Num()),
        "The groups of up to 128 triangles that it draws in, those of its simpler copies included");
    Geometry.AddFact("Draws", FString::GroupDigits(Mesh.Sections.Num()));
    Geometry.AddFact("Images", FString::GroupDigits(LEditorTextLibrary::CountImages(Mesh)));
    Geometry.AddFact("Nodes", FString::GroupDigits(Mesh.Nodes.Num()));
    Geometry.AddFact("Size", LEditorTextLibrary::FormatSize(Size), "Length, width and height");
    Sections.Add(MoveTemp(Geometry));

    Sections.Add(MakeMaterials(Mesh));

    // The shapes the art gives for collision, counted by type
    if (!Mesh.Collision.IsEmpty())
    {
        int32 Counts[ShapeTypes] = {};
        for (const FMeshCollision& Shape : Mesh.Collision)
        {
            ++Counts[static_cast<int32>(Shape.Shape)];
        }
        TArray<FString> Parts;
        for (int32 Type = 0; Type < ShapeTypes; ++Type)
        {
            if (Counts[Type] > 0)
            {
                Parts.Add(FString::FormatCount(Counts[Type], ShapeNames[Type], ShapePluralNames[Type]));
            }
        }
        FAssetFactSectionView Collision = FAssetFactSectionView("Collision");
        Collision.AddFact("Shapes", FString::Join(Parts, ", "));
        Sections.Add(MoveTemp(Collision));
    }

    // What reading the file left out, a row each
    FAssetFactSectionView Warnings = FAssetFactSectionView("Warnings");
    for (const FString& Warning : Mesh.Warnings)
    {
        Warnings.AddWarning(Warning);
    }
    Sections.Add(MoveTemp(Warnings));
}

FAssetFactSectionView LMeshFactsLibrary::MakeMaterials(const FMeshData& Mesh)
{
    FAssetFactSectionView Materials = FAssetFactSectionView("Materials");
    FString RunValue;
    int32 RunStart = 0;
    for (int32 Slot = 0; Slot < Mesh.Materials.Num(); ++Slot)
    {
        const FMeshMaterial& Material = Mesh.Materials[Slot];
        const int32 Images[] = {Material.BaseColorImage, Material.MetalRoughImage, Material.NormalImage, Material.OcclusionImage,
            Material.EmissiveImage};
        int32 Count = 0;
        for (const int32 Image : Images)
        {
            Count += Image >= 0 ? 1 : 0;
        }
        const FString Value = Count > 0 ? FString::FormatCount(Count, "image", "images") : FString("Color only");
        if (Slot > 0 && Value == RunValue)
        {
            FAssetFactView& Run = Materials.Facts.Last();
            Run.Label = FString::Format("Slots {} to {}", RunStart, Slot);
            Run.Value = FString::Format("{} each", Value);
            Run.Tooltip = FString::Format("{} slots", Slot - RunStart + 1);
            continue;
        }
        RunValue = Value;
        RunStart = Slot;
        Materials.AddFact(FString::Format("Slot {}", Slot), Value,
            FString::Format("Metallic {:.2f}, roughness {:.2f}", Material.Metallic, Material.Roughness));
    }
    return Materials;
}

TOptional<FAssetSizeHintView> LMeshFactsLibrary::FindSizeHint(const FVector& Size)
{
    // A model made in centimeters comes in a hundred times too large, and the other way around
    const float Largest = LMathLibrary::Max(Size.X, LMathLibrary::Max(Size.Y, Size.Z));
    if (Largest <= 0.0f || (Largest >= SmallestUsual && Largest <= LargestUsual))
    {
        return {};
    }
    const bool bLarge = Largest > LargestUsual;
    FAssetSizeHintView Hint;
    Hint.Text = FString::Format("It is {} {}. Is that right?", LEditorTextLibrary::FormatLength(Largest), bLarge ? "long" : "small");
    Hint.Fix = bLarge ? "Make 100 Times Smaller" : "Make 100 Times Larger";
    Hint.Factor = bLarge ? 0.01f : 100.0f;
    return Hint;
}
