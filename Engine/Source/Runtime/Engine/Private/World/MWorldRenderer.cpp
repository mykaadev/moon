#include "World/MWorldRenderer.h"

#include "Physics2D/Debug/FPhysics2DDebug.h"
#include "Assets/MAssetManager.h"
#include "Rendering/FCamera2D.h"
#include "Rendering/MRenderer.h"
#include "Rendering/MTexture.h"
#include "Components/Data/Components.h"
#include "Debug/MDebugDraw.h"
#include "World/Library/FTopDownPlane.h"
#include "World/MWorld.h"

static constexpr FLogCategory LogWorldRenderer{"World"};

MWorldRenderer::MWorldRenderer(MAssetManager& InAssets)
    : Assets(InAssets)
{
}

MWorldRenderer::~MWorldRenderer() = default;

void MWorldRenderer::ApplyCamera(MWorld& World, MRenderer& Renderer, float Alpha)
{
    const FCameraComponent* Best = nullptr;
    FTransform BestTransform;
    World.Each<FCameraComponent, FTransformComponent>([&Best, &BestTransform, Alpha](MEntity, const FCameraComponent& Camera, const FTransformComponent& Transform)
    {
        if (Camera.bActive && (Best == nullptr || Camera.Priority > Best->Priority))
        {
            Best = &Camera;
            BestTransform = FTransform::Blend(Transform.PreviousWorld, Transform.World, Alpha);
        }
    });
    if (Best == nullptr)
    {
        return;
    }

    const FVector2 Viewport = Renderer.GetOutputSize();
    FCamera2D Camera;
    Camera.Center = FTopDownPlane::ToPlane(BestTransform.Location);
    Camera.PixelsPerCentimeter = FMath::Min(Viewport.X, Viewport.Y) / FMath::Max(Best->ViewSize, 1.0f);
    Renderer.SetCamera(Camera);
}

void MWorldRenderer::DrawSprites(MWorld& World, MRenderer& Renderer, float Alpha)
{
    // The sprites to draw, sorted by draw order; of equal ones, by entity, so the order is the same every frame
    struct FSpriteToDraw final
    {
        /** The sprite */
        const FSpriteComponent* Sprite = nullptr;

        /** Where it is this frame */
        FTransform Transform;

        /** The entity's number */
        uint32 Number = 0;
    };
    TArray<FSpriteToDraw> Sprites;
    World.Each<FSpriteComponent, FTransformComponent>([&Sprites, Alpha](MEntity Entity, const FSpriteComponent& Sprite, const FTransformComponent& Transform)
    {
        if (Sprite.bVisible && Sprite.Texture.IsValid() && Entity.IsActive())
        {
            Sprites.Add({&Sprite, FTransform::Blend(Transform.PreviousWorld, Transform.World, Alpha), Entity.GetNumber()});
        }
    });
    Sprites.Sort([](const FSpriteToDraw& Left, const FSpriteToDraw& Right)
    {
        return Left.Sprite->DrawOrder != Right.Sprite->DrawOrder ? Left.Sprite->DrawOrder < Right.Sprite->DrawOrder : Left.Number < Right.Number;
    });

    for (const FSpriteToDraw& Entry : Sprites)
    {
        const MTexture* const Texture = FindTexture(Entry.Sprite->Texture);
        if (Texture == nullptr)
        {
            continue;
        }
        // The texture's width lies along the entity's forward axis
        const FVector2 Size{Entry.Sprite->Size.X * Entry.Transform.Scale.X, Entry.Sprite->Size.Y * Entry.Transform.Scale.Y};
        Renderer.DrawSprite(*Texture, FTopDownPlane::ToPlane(Entry.Transform.Location), Size, FTopDownPlane::ToPlaneAngle(Entry.Transform.Rotation), Entry.Sprite->Tint);
    }
}

const MTexture* MWorldRenderer::FindTexture(FAssetId Id)
{
    if (const TSharedPtr<MTexture>* const Known = Textures.Find(Id))
    {
        return Known->Get();
    }
    TResult<TSharedPtr<MTexture>> Loaded = Assets.LoadTexture(Id);
    if (Loaded.IsError())
    {
        FLog::Error(LogWorldRenderer, "A sprite's texture cannot be loaded: {}", Loaded.GetError().Message);
        Textures.Add(Id, TSharedPtr<MTexture>());
        return nullptr;
    }
    Textures.Add(Id, Loaded.StealValue());
    return Textures.Find(Id)->Get();
}

void MWorldRenderer::DrawDebug(MWorld& World, MRenderer& Renderer, float Alpha, const MDebugDraw& Debug)
{
    TArray<FDebugShape> Colliders;
    FPhysics2DDebug::AddColliderShapes(Debug, World, Alpha, Colliders);
    for (const FDebugShape& Shape : Colliders)
    {
        DrawShape(Renderer, Shape);
    }
    for (const FDebugShape& Shape : Debug.GetShapes())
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
