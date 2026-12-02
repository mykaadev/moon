#include "World/MWorldRenderer.h"

#include "World/Data/FRenderFrame.h"

#include "Assets/MAssetManager.h"
#include "Rendering/FCamera2D.h"
#include "Rendering/MRenderer.h"
#include "Rendering/MTexture.h"
#include "Debug/MDebugDraw.h"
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
    for (const FRenderSprite& Sprite : Frame.Sprites)
    {
        if (const MTexture* const Texture = FindTexture(Sprite.Texture))
        {
            Renderer.DrawSprite(*Texture, Sprite.Center, Sprite.Size, Sprite.Angle, Sprite.Tint, Sprite.RegionPosition, Sprite.RegionSize);
        }
    }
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
