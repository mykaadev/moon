#include "Common/Library/FEntityIcons.h"

#include "Common/Library/FAssetThumbnails.h"
#include "Components/Data/Components.h"
#include "Terrain/Components/TerrainComponents.h"
#include "World/MWorld.h"

EUIIcon FEntityIcons::GetIcon(MEntity Entity)
{
    if (IsPrefabInstance(Entity))
    {
        return EUIIcon::Prefab;
    }
    if (Entity.Has<FCameraComponent>())
    {
        return EUIIcon::Scene;
    }
    return Entity.Has<FSpriteComponent>() ? EUIIcon::Sprite : EUIIcon::Entity;
}

FColor FEntityIcons::GetColor(MEntity Entity)
{
    if (IsPrefabInstance(Entity))
    {
        return FAssetThumbnails::GetTypeColor(EAssetType::Prefab);
    }
    if (Entity.Has<FDirectionalLightComponent>() || Entity.Has<FSkyLightComponent>() || Entity.Has<FPointLightComponent>()
        || Entity.Has<FSpotLightComponent>())
    {
        return LightColor;
    }
    if (Entity.Has<FCameraComponent>())
    {
        return CameraColor;
    }
    if (Entity.Has<FTerrainComponent>())
    {
        return TerrainColor;
    }
    if (Entity.Has<FStaticMeshComponent>() || Entity.Has<FScatterComponent>())
    {
        return FAssetThumbnails::GetTypeColor(EAssetType::Mesh);
    }
    if (Entity.Has<FAreaComponent>())
    {
        return AreaColor;
    }
    return Entity.Has<FSpriteComponent>() ? FAssetThumbnails::GetTypeColor(EAssetType::Texture) : OtherColor;
}

bool FEntityIcons::IsPrefabInstance(MEntity Entity)
{
    const FPrefabLinkComponent* const Link = Entity.Find<FPrefabLinkComponent>();
    return Link != nullptr && Link->Path.IsEmpty();
}
