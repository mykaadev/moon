#include "Common/Library/FEditorText.h"

#include "Meshes/Library/FMeshes.h"
#include "Profiling/Library/FTrace.h"

// The bytes in a kilobyte
static constexpr uint64 Kilobyte = 1024;

FString FEditorText::FormatAge(double Time)
{
    const double Seconds = static_cast<double>(FTrace::Now()) * 1.0e-9 - Time;
    if (Seconds < 60.0)
    {
        return FString("now");
    }
    if (Seconds < 3600.0)
    {
        return FString::Format("{} min", static_cast<int32>(Seconds / 60.0));
    }
    return FString::Format("{} h", static_cast<int32>(Seconds / 3600.0));
}

TArray<FString> FEditorText::DescribeMesh(const FMeshData& Mesh)
{
    // Its triangles, draws, images and nodes
    int32 Sockets = 0;
    for (const FMeshNode& Node : Mesh.Nodes)
    {
        Sockets += Node.bSocket ? 1 : 0;
    }
    const FString CountParts[] = {
        FString::FormatCount(CountTriangles(Mesh), "triangle", "triangles"),
        FString::FormatCount(Mesh.Sections.Num(), "draw", "draws"),
        FString::FormatCount(CountImages(Mesh), "image", "images"),
        FString::FormatCount(Mesh.Nodes.Num(), "node", "nodes"),
        FString::FormatCount(Sockets, "socket", "sockets"),
    };
    const FString Counts = FString::Join(CountParts, Separator);

    // Then how a body collides on it, and only what it has of clusters, parts and warnings
    TArray<FString> More;
    More.Add(Mesh.Collision.IsEmpty() ? FString("collides on its triangles, or a hull when moving")
                                      : FString::FormatCount(Mesh.Collision.Num(), "collision shape", "collision shapes"));
    if (!Mesh.Clusters.IsEmpty())
    {
        More.Add(FString::FormatCount(Mesh.Clusters.Num(), "cluster", "clusters"));
    }
    if (!Mesh.Parts.IsEmpty())
    {
        // Parts draw only on entities whose mesh component names them, so the list says which they are
        const TArray<FString> Names = FMeshes::GetPartNames(Mesh);
        const FString Parts = FString::FormatCount(Names.Num(), "part", "parts");
        More.Add(FString::Format("{} ({}), drawn only by entities that name them", Parts, FString::Join(Names, ", ")));
    }
    if (!Mesh.Warnings.IsEmpty())
    {
        More.Add(FString::FormatCount(Mesh.Warnings.Num(), "warning", "warnings"));
    }
    return {Counts, FString::Join(More, Separator)};
}

int32 FEditorText::CountTriangles(const FMeshData& Mesh)
{
    int32 Triangles = 0;
    for (const FMeshSection& Section : Mesh.Sections)
    {
        Triangles += static_cast<int32>(Section.IndexCount / 3);
    }
    return Triangles;
}

int32 FEditorText::CountImages(const FMeshData& Mesh)
{
    TArray<int32> Images;
    for (const FMeshMaterial& Material : Mesh.Materials)
    {
        const int32 MaterialImages[] = {Material.BaseColorImage, Material.MetalRoughImage, Material.NormalImage, Material.OcclusionImage,
            Material.EmissiveImage};
        for (const int32 Image : MaterialImages)
        {
            if (Image >= 0)
            {
                Images.AddUnique(Image);
            }
        }
    }
    return Images.Num();
}

FString FEditorText::FormatBytes(uint64 Bytes)
{
    if (Bytes < Kilobyte)
    {
        return FString::Format("{} B", Bytes);
    }
    // Kilobytes that round up to 1024 read as megabytes instead
    if (const uint64 Kilobytes = (Bytes + Kilobyte / 2) / Kilobyte; Kilobytes < Kilobyte)
    {
        return FString::Format("{} KB", Kilobytes);
    }
    return FString::Format("{:.1f} MB", static_cast<double>(Bytes) / static_cast<double>(Kilobyte * Kilobyte));
}

FString FEditorText::FormatLength(float Centimeters)
{
    if (Centimeters < 100.0f)
    {
        return FString::Format("{:.1f} cm", Centimeters);
    }
    const float Meters = Centimeters * 0.01f;
    return Meters < 100.0f ? FString::Format("{:.2f} m", Meters)
                           : FString::Format("{} m", FString::GroupDigits(FMath::RoundToInt(Meters)));
}

FString FEditorText::FormatSize(const FVector& Centimeters)
{
    const bool bMeters = FMath::Max(Centimeters.X, FMath::Max(Centimeters.Y, Centimeters.Z)) >= 100.0f;
    const FVector Shown = bMeters ? Centimeters * 0.01f : Centimeters;
    return bMeters ? FString::Format("{:.2f} \xC3\x97 {:.2f} \xC3\x97 {:.2f} m", Shown.X, Shown.Y, Shown.Z)
                   : FString::Format("{:.1f} \xC3\x97 {:.1f} \xC3\x97 {:.1f} cm", Shown.X, Shown.Y, Shown.Z);
}

FString FEditorText::Shorten(FStringView Text)
{
    return Text.Len() > 24 ? FString::Format("{}\xE2\x80\xA6", Text.Left(24)) : FString(Text);
}
