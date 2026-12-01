#include "World/WorldRenderer.h"

#include "Assets/AssetManager.h"
#include "Rendering/Camera2D.h"
#include "Rendering/Renderer.h"
#include "Rendering/Texture.h"
#include "World/Components.h"
#include "World/TopDownPlane.h"
#include "World/World.h"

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
    World.Each<FCameraComponent, FTransformComponent>([&Best, &BestTransform, Alpha](FEntity, const FCameraComponent& Camera, const FTransformComponent& Transform)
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
    World.Each<FSpriteComponent, FTransformComponent>([&Sprites, Alpha](FEntity Entity, const FSpriteComponent& Sprite, const FTransformComponent& Transform)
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
