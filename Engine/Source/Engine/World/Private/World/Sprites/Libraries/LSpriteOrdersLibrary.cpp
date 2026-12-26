#include "World/Sprites/Libraries/LSpriteOrdersLibrary.h"

#include "World/Components/CSceneSettingsComponent.h"
#include "World/Components/CSpriteComponent.h"
#include "World/Objects/MWorld.h"
#include "World/Scenes/Libraries/LSceneLibrary.h"

FSpriteOrder LSpriteOrdersLibrary::Make(FEntity Entity, const CSpriteComponent& Sprite)
{
    // Up to the first one that stands alone
    FSpriteOrder Order;
    Order.Lead = Entity;
    const CSpriteComponent* Lead = &Sprite;
    while (Lead->bWithParent)
    {
        const FEntity Parent = Order.Lead.GetParent();
        const CSpriteComponent* const Above = Parent.IsValid() ? Parent.FindComponent<CSpriteComponent>() : nullptr;
        if (Above == nullptr)
        {
            break;
        }
        Order.Lead = Parent;
        Lead = Above;
    }
    Order.DrawOrder = Lead->DrawOrder;
    Order.Texture = Lead->Texture;
    Order.Part = Order.Lead == Entity ? 0 : Sprite.DrawOrder;
    Order.Number = Entity.GetNumber();
    return Order;
}

bool LSpriteOrdersLibrary::IsDrawnBefore(const FSpriteOrder& Left, const FSpriteOrder& Right)
{
    if (Left.DrawOrder != Right.DrawOrder)
    {
        return Left.DrawOrder < Right.DrawOrder;
    }
    if (Left.Height != Right.Height)
    {
        return Left.Height > Right.Height;
    }
    if (Left.Texture != Right.Texture)
    {
        // Those that share a texture are drawn at once
        return Left.Texture.GetTypeHash() < Right.Texture.GetTypeHash();
    }
    if (Left.Lead != Right.Lead)
    {
        return Left.Lead.GetNumber() < Right.Lead.GetNumber();
    }
    return Left.Part != Right.Part ? Left.Part < Right.Part : Left.Number < Right.Number;
}

bool LSpriteOrdersLibrary::IsByHeight(MWorld& World)
{
    const FEntity Settings = LSceneLibrary::FindSettings(World);
    const CSceneSettingsComponent* const Scene = Settings.IsValid() ? Settings.FindComponent<CSceneSettingsComponent>() : nullptr;
    return Scene != nullptr && Scene->SpriteSort == ESpriteSort::DrawOrderThenHeight;
}
