#include "Rendering/Objects/MRenderer.h"

#include "Rendering/Assets/ATextureAsset.h"
#include "Rendering/Libraries/LDebugShapesLibrary.h"
#include "Rendering/Libraries/LRenderViewsLibrary.h"
#include "Rendering/Types/FDrawList.h"
#include "Rendering/Types/FFlatLights.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"

// The texture coordinates of a quad that shows a whole texture
static constexpr TStaticArray<FVector2, 4> UnitQuadCoordinates = {
    FVector2(0.0f, 0.0f), FVector2(1.0f, 0.0f), FVector2(1.0f, 1.0f), FVector2(0.0f, 1.0f)};

void MRenderer::SetCamera(const FCameraView& InCamera)
{
    Camera = InCamera;
}

void MRenderer::SetLook(const FViewLook& InLook)
{
    Look = InLook;
}

void MRenderer::FillRect(FVector2 Position, FVector2 Size, FColor Color)
{
    const TStaticArray<FVector2, 4> Corners = {
        Position, FVector2(Position.X + Size.X, Position.Y), Position + Size, FVector2(Position.X, Position.Y + Size.Y)};
    AddQuad(Corners, UnitQuadCoordinates, Color, 0);
}

void MRenderer::DrawTexture(
    const ATextureAsset& Texture, FVector2 Position, FVector2 Size, float RotationRadians, FColor Tint)
{
    DrawTexturePart(Texture, FVector2::Zero(), Texture.GetSize(), Position, Size, Tint, RotationRadians);
}

void MRenderer::DrawSprite(const ATextureAsset& Texture, FVector2 Center, FVector2 WorldSize, float RotationRadians,
    FColor Tint, FVector2 RegionPosition, FVector2 RegionSize)
{
    const FVector2 ScreenCenter = Camera.PlaneToScreen(Center, GetOutputSize());
    const FVector2 ScreenSize = WorldSize * Camera.PixelsPerCentimeter;
    const bool bWhole = RegionSize.X <= 0.0f || RegionSize.Y <= 0.0f;
    DrawTexturePart(Texture, bWhole ? FVector2::Zero() : RegionPosition, bWhole ? Texture.GetSize() : RegionSize,
        ScreenCenter - ScreenSize * 0.5f, ScreenSize, Tint, RotationRadians);
}

void MRenderer::DrawWorldCircle(FVector2 Center, float Radius, FColor Color, float Thickness)
{
    static constexpr int32 SegmentCount = 64;
    const FVector2 OutputSize = GetOutputSize();
    const TArray<FVector2> Ring = LDebugShapesLibrary::GetCirclePoints(SegmentCount);
    for (int32 Index = 0; Index + 1 < Ring.Num(); ++Index)
    {
        DrawLine(Camera.PlaneToScreen(Center + Ring[Index] * Radius, OutputSize),
            Camera.PlaneToScreen(Center + Ring[Index + 1] * Radius, OutputSize), Color, Thickness);
    }
}

void MRenderer::DrawWorldLine(FVector2 From, FVector2 To, FColor Color, float Thickness)
{
    const FVector2 OutputSize = GetOutputSize();
    DrawLine(Camera.PlaneToScreen(From, OutputSize), Camera.PlaneToScreen(To, OutputSize), Color, Thickness);
}

void MRenderer::SetFlatLights(const FFlatLights& Lights, const FCameraView& View)
{
    const FVector2 Size = GetOutputSize();
    const auto ToClip = [&View, &Lights, Size](FVector2 Point) { return View.ToClip(Lights.Plane.FromPlane(Point), Size); };
    const FVector Origin = ToClip(FVector2());
    FDrawFlatView Drawn;
    Drawn.Size = Size;
    Drawn.Even = Lights.Even * Lights.Exposure;
    Drawn.Sun = Lights.Sun * Lights.Exposure;
    Drawn.Right = ToClip(FVector2(1.0f, 0.0f)) - Origin;
    Drawn.Up = ToClip(FVector2(0.0f, 1.0f)) - Origin;
    Drawn.FirstLight = DrawList->FlatLights.Num();
    Drawn.LightCount = Lights.Each.Num();
    const uint32 FirstCloseness = static_cast<uint32>(DrawList->FlatCloseness.Num());
    DrawList->FlatCloseness.Append(Lights.Closeness);
    for (const FFlatLight& Light : Lights.Each)
    {
        FDrawFlatLight& Each = DrawList->FlatLights.Emplace();
        Each.Clip = ToClip(Light.Position);
        Each.Range = Light.Range;
        Each.Intensity = FVector(Light.Intensity.R, Light.Intensity.G, Light.Intensity.B) * Lights.Exposure;
        Each.Height = Light.Height;
        Each.Direction = Light.Direction;
        Each.Depth = Light.Depth;
        Each.CosInner = Light.CosInner;
        Each.CosOuter = Light.CosOuter;
        Each.Size = Light.Size;
        Each.FirstCloseness = Light.FirstCloseness != IndexNone ? FirstCloseness + static_cast<uint32>(Light.FirstCloseness) : FDrawFlatLight::NoShadows;
    }

    // The way to the sun as the picture shows it, as long as it is on the plane
    FDrawFlatLight& Sun = DrawList->FlatLights.Emplace();
    const FVector Way = Drawn.Right * Lights.ToSun.X + Drawn.Up * Lights.ToSun.Y;
    const FVector2 Shown = FVector2(Way.X * Size.X, Way.Y * Size.Y).GetSafeNormal() * Lights.ToSun.Length();
    Sun.Intensity = FVector(Drawn.Sun.R, Drawn.Sun.G, Drawn.Sun.B);
    Sun.Direction = FVector(Shown.X, Shown.Y, 0.0f);
    if (Lights.Fog.IsSet())
    {
        const FFlatFog& Fog = Lights.Fog.GetValue();
        const FLinearColor Color = Fog.bLightShafts ? Fog.Color : Fog.Color * (Drawn.Even + Drawn.Sun);
        Drawn.FogColor = FVector(Color.R, Color.G, Color.B);
        Drawn.bFogGlows = Fog.bLightShafts;
        Drawn.bFogThins = Fog.IsThinner();

        // A square around the height where it starts to thin out, over all that the view sees
        FDrawFlatLight& Heights = DrawList->FlatLights.Emplace();
        Heights.Clip = ToClip(FVector2((Lights.Min.X + Lights.Max.X) * 0.5f, Fog.Base));
        Heights.Range = 1.0f + LMathLibrary::Max((Lights.Max.X - Lights.Min.X) * 0.5f,
            LMathLibrary::Max(LMathLibrary::Abs(Lights.Max.Y - Fog.Base), LMathLibrary::Abs(Lights.Min.Y - Fog.Base)));
        Heights.Height = Fog.Height;
    }
    DrawList->Passes.Last().FlatViews.Add(Drawn);
}

void MRenderer::RunPostProcesses(TArrayView<const FPostProcessRun> Runs)
{
    if (Runs.IsEmpty())
    {
        return;
    }
    const FViewportArea Area = GetViewport();
    FDrawPass& Pass = DrawList->Passes.Last();
    FDrawOver& Over = Pass.Overs.Emplace();
    Over.BatchCount = Pass.Batches.Num();
    Over.ViewportPosition = Area.Position;
    Over.ViewportSize = Area.Size;
    Over.Runs.Append(Runs.GetData(), Runs.Num());
}

void MRenderer::DrawTriangles(const ATextureAsset* Texture, TArrayView<const FRenderVertex> Vertices, TArrayView<const int32> Indices, const FFlatLook& FlatLook)
{
    FDrawBatch& Batch = GetBatch(FlatLook);
    const uint32 First = static_cast<uint32>(DrawList->Vertices.Num());
    FDrawVertex Drawn;
    Drawn.Texture = static_cast<uint16>(Texture != nullptr ? Texture->Image->TextureIndex : 0);
    Drawn.NormalMap = static_cast<uint16>(FlatLook.NormalMap != nullptr ? FlatLook.NormalMap->Image->TextureIndex : 0);
    for (const FRenderVertex& Vertex : Vertices)
    {
        Drawn.Position = Vertex.Position;
        Drawn.TextureCoordinate = Vertex.TextureCoordinate;
        Drawn.Color = GetViewColor(Vertex.Color, Batch);
        DrawList->Vertices.Add(Drawn);
    }
    for (const int32 Index : Indices)
    {
        DrawList->Indices.Add(First + static_cast<uint32>(Index));
    }
    Batch.IndexCount += static_cast<uint32>(Indices.Num());
}

void MRenderer::DrawLine(FVector2 From, FVector2 To, FColor Color, float Thickness)
{
    // A line is a thin rectangle along it, at least a pixel wide
    const FVector2 Along = To - From;
    const float Length = Along.Length();
    if (Length <= 0.0f)
    {
        return;
    }
    const FVector2 Side = FVector2(-Along.Y, Along.X) * (LMathLibrary::Max(Thickness, 1.0f) * 0.5f / Length);
    const TStaticArray<FVector2, 4> Corners = {From + Side, To + Side, To - Side, From - Side};
    AddQuad(Corners, UnitQuadCoordinates, Color, 0);
}

void MRenderer::DrawTexturePart(const ATextureAsset& Texture, FVector2 SourcePosition, FVector2 SourceSize,
    FVector2 TargetPosition, FVector2 TargetSize, FColor Tint, float RotationRadians)
{
    // Corners around the center; screen Y points down, so counterclockwise is a negative angle
    const FVector2 Half = TargetSize * 0.5f;
    const FVector2 Center = TargetPosition + Half;
    const float Cosine = LMathLibrary::Cos(-RotationRadians);
    const float Sine = LMathLibrary::Sin(-RotationRadians);
    const FVector2 Offsets[4] = {FVector2(-Half.X, -Half.Y), FVector2(Half.X, -Half.Y), FVector2(Half.X, Half.Y),
        FVector2(-Half.X, Half.Y)};
    TStaticArray<FVector2, 4> Corners;
    for (int32 Corner = 0; Corner < 4; ++Corner)
    {
        const FVector2 Offset = Offsets[Corner];
        Corners[Corner] = Center + FVector2(Offset.X * Cosine - Offset.Y * Sine, Offset.X * Sine + Offset.Y * Cosine);
    }
    const FVector2 TextureSize = Texture.GetSize();
    const FVector2 Min = FVector2(SourcePosition.X / TextureSize.X, SourcePosition.Y / TextureSize.Y);
    const FVector2 Max = FVector2((SourcePosition.X + SourceSize.X) / TextureSize.X, (SourcePosition.Y + SourceSize.Y) / TextureSize.Y);
    const TStaticArray<FVector2, 4> Coordinates = {Min, FVector2(Max.X, Min.Y), Max, FVector2(Min.X, Max.Y)};
    AddQuad(Corners, Coordinates, Tint, Texture.Image->TextureIndex);
}

void MRenderer::AddQuad(const TStaticArray<FVector2, 4>& Corners, const TStaticArray<FVector2, 4>& Coordinates,
    FColor Color, uint32 Texture)
{
    FDrawBatch& Batch = GetBatch();
    const uint32 First = static_cast<uint32>(DrawList->Vertices.Num());
    FDrawVertex Drawn;
    Drawn.Color = GetViewColor(Color, Batch);
    Drawn.Texture = static_cast<uint16>(Texture);
    for (int32 Corner = 0; Corner < 4; ++Corner)
    {
        Drawn.Position = Corners[Corner];
        Drawn.TextureCoordinate = Coordinates[Corner];
        DrawList->Vertices.Add(Drawn);
    }
    for (const uint32 Index : {0u, 1u, 2u, 0u, 2u, 3u})
    {
        DrawList->Indices.Add(First + Index);
    }
    Batch.IndexCount += 6;
}

FColor MRenderer::GetViewColor(FColor Color, const FDrawBatch& Batch) const
{
    if (Look.Color == EViewColor::Draws)
    {
        // A batch is one GPU draw; where its indices start tells it from the frame's other batches, and the number of its tiles from those
        return LRenderViewsLibrary::GetHashColor(Batch.Tiles != IndexNone ? ~static_cast<uint32>(Batch.Tiles) : Batch.FirstIndex).WithAlpha(Color.A);
    }
    if (!Look.HasLayers())
    {
        return Color;
    }
    // Only the step's color, kept as faint as the tint, so see-through sprites add less
    return LRenderViewsLibrary::GetComplexityColor(1).WithAlpha(Color.A);
}

FDrawBatch& MRenderer::GetBatch(const FFlatLook& FlatLook)
{
    // What looks the same in the same place joins the last batch, unless post processes run between them
    const FDrawPass& Pass = DrawList->Passes.Last();
    if (Pass.Batches.Num() <= (Pass.Overs.IsEmpty() ? 0 : Pass.Overs.Last().BatchCount))
    {
        return AddBatch(FlatLook);
    }
    const FDrawBatch Next = MakeBatch(FlatLook);
    FDrawBatch& Last = DrawList->Passes.Last().Batches.Last();
    const bool bJoins = Last.ViewportPosition == Next.ViewportPosition && Last.ViewportSize == Next.ViewportSize && Last.FirstIndex + Last.IndexCount == Next.FirstIndex
        && Last.Tiles == IndexNone && Last.Water == IndexNone && Last.bLayers == Next.bLayers && Last.bNormals == Next.bNormals && Last.bAdds == Next.bAdds && Last.bLit == Next.bLit
        && Last.Fog == Next.Fog && Last.FlatView == Next.FlatView;
    if (!bJoins)
    {
        return AddBatch(FlatLook);
    }
    Last.bBumps = Last.bBumps || Next.bBumps;
    return Last;
}

FDrawBatch& MRenderer::AddBatch(const FFlatLook& FlatLook)
{
    return DrawList->Passes.Last().Batches.Emplace(MakeBatch(FlatLook));
}

FDrawBatch MRenderer::MakeBatch(const FFlatLook& FlatLook) const
{
    const FViewportArea Area = GetViewport();
    const int32 FlatView = DrawList->Passes.Last().FlatViews.Num() - 1;
    FDrawBatch Batch;
    Batch.ViewportPosition = Area.Position;
    Batch.ViewportSize = Area.Size;
    Batch.FirstIndex = static_cast<uint32>(DrawList->Indices.Num());
    Batch.bLayers = Look.HasLayers();
    Batch.bNormals = Look.Color == EViewColor::Normals;
    Batch.bAdds = FlatLook.bAdds;
    Batch.bBumps = FlatLook.NormalMap != nullptr;
    Batch.bLit = FlatLook.bLit && FlatView != IndexNone;
    Batch.Fog = FlatView != IndexNone ? FlatLook.Fog : 0.0f;
    Batch.FlatView = Batch.bLit || Batch.Fog > 0.0f ? FlatView : IndexNone;
    return Batch;
}
