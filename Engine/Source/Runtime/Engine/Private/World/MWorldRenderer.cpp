#include "World/MWorldRenderer.h"

#include "Assets/MAssetManager.h"
#include "Debug/MDebugDraw.h"
#include "Rendering/FCamera2D.h"
#include "Rendering/MRenderer.h"
#include "Rendering/MTexture.h"
#include "World/Data/FRenderFrame.h"
#include "World/Library/FSpriteBatches.h"
#include "World/Library/FTopDownPlane.h"

static constexpr FLogCategory LogWorldRenderer{"World"};

MWorldRenderer::MWorldRenderer(MAssetManager& InAssets)
    : Assets(InAssets)
{
}

MWorldRenderer::~MWorldRenderer() = default;

void MWorldRenderer::ApplyCamera(const FRenderFrame& Frame, MRenderer& Renderer)
{
    if (!Frame.Camera.bValid)
    {
        return;
    }
    const FVector2 Viewport = Renderer.GetOutputSize();
    FCamera2D Camera;
    Camera.Center = Frame.Camera.Center;
    Camera.PixelsPerCentimeter = FMath::Min(Viewport.X, Viewport.Y) / Frame.Camera.ViewSize;
    Renderer.SetCamera(Camera);
}

void MWorldRenderer::DrawSprites(const FRenderFrame& Frame, MRenderer& Renderer)
{
    // Each run of sprites that share a texture is one call: their triangles, with their tints and regions in the corners
    const TArray<FSpriteBatch> Batches = FSpriteBatches::MakeBatches(Frame.Sprites);
    const FCamera2D Camera = Renderer.GetCamera();
    const FVector2 OutputSize = Renderer.GetOutputSize();
    TArray<FRenderVertex> Vertices;
    TArray<int32> Indices;
    for (const FSpriteBatch& Batch : Batches)
    {
        const MTexture* const Texture = FindTexture(Batch.Texture);
        if (Texture == nullptr)
        {
            continue;
        }
        Vertices.SetNum(0);
        Indices.SetNum(0);
        for (int32 Index = Batch.First; Index < Batch.First + Batch.Count; ++Index)
        {
            FSpriteBatches::AddQuad(Vertices, Indices, Frame.Sprites[Index], Camera, OutputSize, Texture->GetSize());
        }
        Renderer.DrawTriangles(Texture, Vertices, Indices);
    }
    ENGINE_TRACE_COUNTER("Render.Sprites", Frame.Sprites.Num());
    ENGINE_TRACE_COUNTER("Render.SpriteBatches", Batches.Num());
}

const MTexture* MWorldRenderer::FindTexture(FAssetId Id)
{
    // A texture that is not loaded yet is requested, and drawn once a worker has decoded it
    if (const TSharedPtr<MTexture> Texture = Assets.FindTexture(Id))
    {
        return Texture.Get();
    }
    Assets.RequestTexture(Id);
    return nullptr;
}

void MWorldRenderer::DrawDebug(const FRenderFrame& Frame, MRenderer& Renderer)
{
    for (const FDebugShape& Shape : Frame.DebugShapes)
    {
        DrawShape(Renderer, Shape);
    }
}

void MWorldRenderer::DrawShape(MRenderer& Renderer, const FDebugShape& Shape)
{
    const FVector2 Center = FTopDownPlane::ToPlane(Shape.From);
    switch (Shape.Kind)
    {
        case EDebugShape::Line:
            Renderer.DrawWorldLine(Center, FTopDownPlane::ToPlane(Shape.To), Shape.Color);
            break;
        case EDebugShape::Circle:
            Renderer.DrawWorldCircle(Center, Shape.Radius, Shape.Color);
            break;
        case EDebugShape::Box:
        {
            // The corners, turned with the box's facing: X along it, Y across
            const FVector2 Along = FVector2::FromAngle(FTopDownPlane::ToPlaneAngle(Shape.Rotation)) * (Shape.Size.X * 0.5f);
            const FVector2 Across = FVector2{-Along.Y, Along.X}.GetSafeNormal() * (Shape.Size.Y * 0.5f);
            const FVector2 Corners[] = {Center + Along + Across, Center - Along + Across, Center - Along - Across, Center + Along - Across};
            for (int32 Index = 0; Index < 4; ++Index)
            {
                Renderer.DrawWorldLine(Corners[Index], Corners[(Index + 1) % 4], Shape.Color);
            }
            break;
        }
    }
}
