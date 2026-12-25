#include "Sprites/Library/FSpriteOrders.h"

#include "Components/Data/Components.h"
#include "Scenes/Library/FScene.h"
#include "World/MWorld.h"

FSpriteOrder FSpriteOrders::Make(MEntity Entity, const FSpriteComponent& Sprite)
{
    // Up to the first one that stands alone
    FSpriteOrder Order;
    Order.Lead = Entity;
    const FSpriteComponent* Lead = &Sprite;
    while (Lead->bWithParent)
    {
        const MEntity Parent = Order.Lead.GetParent();
        const FSpriteComponent* const Above = Parent.IsValid() ? Parent.FindComponent<FSpriteComponent>() : nullptr;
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

bool FSpriteOrders::IsDrawnBefore(const FSpriteOrder& Left, const FSpriteOrder& Right)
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

bool FSpriteOrders::IsByHeight(MWorld& World)
{
    const MEntity Settings = FScene::FindSettings(World);
    const FSceneSettingsComponent* const Scene = Settings.IsValid() ? Settings.FindComponent<FSceneSettingsComponent>() : nullptr;
    return Scene != nullptr && Scene->SpriteSort == ESpriteSort::DrawOrderThenHeight;
}
