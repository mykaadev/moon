#include "Common/Library/FEntityIcons.h"

#include "Components/Data/Components.h"
#include "Terrain/Components/TerrainComponents.h"
#include "UI/Widgets/SUI.h"
#include "World/MWorld.h"

EEntityType FEntityIcons::GetType(MEntity Entity)
{
    if (IsPrefabInstance(Entity))
    {
        return EEntityType::Prefab;
    }
    if (Entity.HasComponent<FDirectionalLightComponent>() || Entity.HasComponent<FSkyLightComponent>() || Entity.HasComponent<FPointLightComponent>()
        || Entity.HasComponent<FSpotLightComponent>())
    {
        return EEntityType::Light;
    }
    if (Entity.HasComponent<FCameraComponent>())
    {
        return EEntityType::Camera;
    }
    if (Entity.HasComponent<FTerrainComponent>())
    {
        return EEntityType::Terrain;
    }
    if (Entity.HasComponent<FStaticMeshComponent>() || Entity.HasComponent<FScatterComponent>())
    {
        return EEntityType::Mesh;
    }
    if (Entity.HasComponent<FAreaComponent>())
    {
        return EEntityType::Area;
    }
    return Entity.HasComponent<FSpriteComponent>() ? EEntityType::Sprite : EEntityType::Entity;
}

FStringView FEntityIcons::GetName(EEntityType Type)
{
    switch (Type)
    {
    case EEntityType::Prefab:  return "Prefab";
    case EEntityType::Light:   return "Light";
    case EEntityType::Camera:  return "Camera";
    case EEntityType::Terrain: return "Terrain";
    case EEntityType::Mesh:    return "Mesh";
    case EEntityType::Area:    return "Area";
    case EEntityType::Sprite:  return "Sprite";
    case EEntityType::Entity:  return "Entity";
    }
    return "Entity";
}

EUIIcon FEntityIcons::GetIcon(EEntityType Type)
{
    switch (Type)
    {
    case EEntityType::Prefab: return EUIIcon::Layers;
    case EEntityType::Camera: return EUIIcon::Map;
    case EEntityType::Sprite: return EUIIcon::Image;
    default:                  return EUIIcon::Box;
    }
}

FColor FEntityIcons::GetColor(EEntityType Type)
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    switch (Type)
    {
    case EEntityType::Prefab:  return Colors.Code;
    case EEntityType::Light:   return Colors.EntityLight;
    case EEntityType::Camera:  return Colors.EntityCamera;
    case EEntityType::Terrain: return Colors.EntityTerrain;
    case EEntityType::Mesh:    return Colors.TypeMesh;
    case EEntityType::Area:    return Colors.EntityArea;
    default:                   return Colors.EntityOther;
    }
}

bool FEntityIcons::IsPrefabInstance(MEntity Entity)
{
    const FPrefabLinkComponent* const Link = Entity.FindComponent<FPrefabLinkComponent>();
    return Link != nullptr && Link->Path.IsEmpty();
}
