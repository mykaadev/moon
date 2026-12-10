#include "Common/Library/FEntityIcons.h"

#include "Components/Data/Components.h"
#include "Terrain/Components/TerrainComponents.h"
#include "UI/Widgets/SUI.h"
#include "World/MWorld.h"

EEntityKind FEntityIcons::GetKind(MEntity Entity)
{
    if (IsPrefabInstance(Entity))
    {
        return EEntityKind::Prefab;
    }
    if (Entity.Has<FDirectionalLightComponent>() || Entity.Has<FSkyLightComponent>() || Entity.Has<FPointLightComponent>()
        || Entity.Has<FSpotLightComponent>())
    {
        return EEntityKind::Light;
    }
    if (Entity.Has<FCameraComponent>())
    {
        return EEntityKind::Camera;
    }
    if (Entity.Has<FTerrainComponent>())
    {
        return EEntityKind::Terrain;
    }
    if (Entity.Has<FStaticMeshComponent>() || Entity.Has<FScatterComponent>())
    {
        return EEntityKind::Mesh;
    }
    if (Entity.Has<FAreaComponent>())
    {
        return EEntityKind::Area;
    }
    return Entity.Has<FSpriteComponent>() ? EEntityKind::Sprite : EEntityKind::Entity;
}

FStringView FEntityIcons::GetName(EEntityKind Kind)
{
    switch (Kind)
    {
    case EEntityKind::Prefab:  return "Prefab";
    case EEntityKind::Light:   return "Light";
    case EEntityKind::Camera:  return "Camera";
    case EEntityKind::Terrain: return "Terrain";
    case EEntityKind::Mesh:    return "Mesh";
    case EEntityKind::Area:    return "Area";
    case EEntityKind::Sprite:  return "Sprite";
    case EEntityKind::Entity:  return "Entity";
    }
    return "Entity";
}

EUIIcon FEntityIcons::GetIcon(EEntityKind Kind)
{
    switch (Kind)
    {
    case EEntityKind::Prefab: return EUIIcon::Prefab;
    case EEntityKind::Camera: return EUIIcon::Scene;
    case EEntityKind::Sprite: return EUIIcon::Sprite;
    default:                  return EUIIcon::Entity;
    }
}

FColor FEntityIcons::GetColor(EEntityKind Kind)
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    switch (Kind)
    {
    case EEntityKind::Prefab:  return Colors.Prefab;
    case EEntityKind::Light:   return Colors.EntityLight;
    case EEntityKind::Camera:  return Colors.EntityCamera;
    case EEntityKind::Terrain: return Colors.EntityTerrain;
    case EEntityKind::Mesh:    return Colors.KindMesh;
    case EEntityKind::Area:    return Colors.EntityArea;
    default:                   return Colors.EntityOther;
    }
}

bool FEntityIcons::IsPrefabInstance(MEntity Entity)
{
    const FPrefabLinkComponent* const Link = Entity.Find<FPrefabLinkComponent>();
    return Link != nullptr && Link->Path.IsEmpty();
}
