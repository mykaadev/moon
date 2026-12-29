#include "Rendering/Objects/MRenderer.h"

#include "Rendering/Types/FDrawList.h"
#include "Rendering/Types/FRenderFlatWater.h"

/** How far beside the water its waves may bend the look, in pixels: a little more than FarthestBend of FlatWater.slang */
static constexpr float FarthestBend = 64.0f;

void MRenderer::DrawWater(const FRenderFlatWater& Water, const FCameraView& View, float Time)
{
    if (!Water.Mesh.IsValid())
    {
        return;
    }
    const FVector2 Size = GetOutputSize();
    TArray<FCameraPoint> Points;
    FVector2 Min = Size;
    FVector2 Max;
    for (const FFlatWaterCorner& Corner : Water.Mesh->Corners)
    {
        const FCameraPoint& Point = Points.Emplace(View.Project(Water.Place.TransformPosition(Corner.Place), Size));
        if (Point.Depth > 0.0f)
        {
            Min = FVector2(LMathLibrary::Min(Min.X, Point.Screen.X), LMathLibrary::Min(Min.Y, Point.Screen.Y));
            Max = FVector2(LMathLibrary::Max(Max.X, Point.Screen.X), LMathLibrary::Max(Max.Y, Point.Screen.Y));
        }
    }
    Min = FVector2(LMathLibrary::Max(Min.X - FarthestBend, 0.0f), LMathLibrary::Max(Min.Y - FarthestBend, 0.0f));
    Max = FVector2(LMathLibrary::Min(Max.X + FarthestBend, Size.X), LMathLibrary::Min(Max.Y + FarthestBend, Size.Y));
    if (Min.X >= Max.X || Min.Y >= Max.Y)
    {
        return;
    }
    TArray<int32> Indices;
    for (int32 First = 0; First + 2 < Water.Mesh->Indices.Num(); First += 3)
    {
        const int32 A = Water.Mesh->Indices[First];
        const int32 B = Water.Mesh->Indices[First + 1];
        const int32 C = Water.Mesh->Indices[First + 2];
        if (Points[A].Depth > 0.0f && Points[B].Depth > 0.0f && Points[C].Depth > 0.0f)
        {
            Indices.Append({A, B, C});
        }
    }
    FFlatLook FlatLook;
    FlatLook.bLit = true;
    FlatLook.Fog = Water.Fog;
    if (!Look.IsPicture())
    {
        // A view that shows something else than the scene's light gets plain triangles in the water's color
        TArray<FRenderVertex> Vertices;
        for (const FCameraPoint& Point : Points)
        {
            Vertices.Emplace(FRenderVertex(Point.Screen, FColor(96, 160, 200, 160), FVector2()));
        }
        DrawTriangles(nullptr, Vertices, Indices, FlatLook);
        return;
    }
    KeepPicture(Min, Max);
    FDrawBatch& Batch = AddBatch(FlatLook);
    Batch.Water = DrawList->Waters.Num();
    Batch.bBumps = !Water.Mesh->bCut;
    FDrawWater& Drawn = DrawList->Waters.Emplace();
    Drawn.Color = Water.Color;
    Drawn.Look = Water.Look;
    Drawn.Time = Time;
    Drawn.bCut = Water.Mesh->bCut;
    const uint32 First = static_cast<uint32>(DrawList->Vertices.Num());
    for (int32 Index = 0; Index < Points.Num(); ++Index)
    {
        const FFlatWaterCorner& Corner = Water.Mesh->Corners[Index];
        const uint32 Depth = LMathLibrary::BitCast<uint32>(Corner.Depth);
        FDrawVertex& Vertex = DrawList->Vertices.Emplace();
        Vertex.Position = Points[Index].Screen;
        Vertex.TextureCoordinate = Corner.Along;
        Vertex.Color = FColor(static_cast<uint8>(LMathLibrary::Clamp(Corner.Falls, 0.0f, 1.0f) * 255.0f), 0, 0, 255);
        Vertex.Texture = static_cast<uint16>(Depth & 0xFFFF);
        Vertex.NormalMap = static_cast<uint16>(Depth >> 16);
    }
    for (const int32 Index : Indices)
    {
        DrawList->Indices.Add(First + static_cast<uint32>(Index));
    }
    Batch.IndexCount = static_cast<uint32>(Indices.Num());
}

void MRenderer::KeepPicture(FVector2 Min, FVector2 Max)
{
    // Water over water with nothing between them sees the same picture, which then only has to be larger
    const FViewportArea Area = GetViewport();
    FDrawPass& Pass = DrawList->Passes.Last();
    bool bSame = !Pass.Overs.IsEmpty() && Pass.Overs.Last().Runs.IsEmpty() && Pass.Overs.Last().ViewportPosition == Area.Position
        && Pass.Overs.Last().ViewportSize == Area.Size;
    for (int32 Index = bSame ? Pass.Overs.Last().BatchCount : 0; bSame && Index < Pass.Batches.Num(); ++Index)
    {
        bSame = Pass.Batches[Index].Water != IndexNone;
    }
    if (!bSame)
    {
        FDrawOver& Kept = Pass.Overs.Emplace();
        Kept.BatchCount = Pass.Batches.Num();
        Kept.ViewportPosition = Area.Position;
        Kept.ViewportSize = Area.Size;
        Kept.Min = Min;
        Kept.Max = Max;
        return;
    }
    FDrawOver& Kept = Pass.Overs.Last();
    Kept.Min = FVector2(LMathLibrary::Min(Kept.Min.X, Min.X), LMathLibrary::Min(Kept.Min.Y, Min.Y));
    Kept.Max = FVector2(LMathLibrary::Max(Kept.Max.X, Max.X), LMathLibrary::Max(Kept.Max.Y, Max.Y));
}
