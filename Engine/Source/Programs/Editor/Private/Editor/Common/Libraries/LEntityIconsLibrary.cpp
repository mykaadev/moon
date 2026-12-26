#include "Editor/Common/Libraries/LEntityIconsLibrary.h"

#include "Terrain/Components/CAreaComponent.h"
#include "Terrain/Components/CTerrainComponent.h"
#include "UI/Libraries/LUILibrary.h"
#include "World/Components/CCameraComponent.h"
#include "World/Components/CDirectionalLightComponent.h"
#include "World/Components/CPointLightComponent.h"
#include "World/Components/CPrefabLinkComponent.h"
#include "World/Components/CSkyLightComponent.h"
#include "World/Components/CSpotLightComponent.h"
#include "World/Components/CSpriteComponent.h"
#include "World/Components/CStaticMeshComponent.h"
#include "World/Objects/MWorld.h"

EEntityType LEntityIconsLibrary::GetType(FEntity Entity)
{
    if (IsPrefabInstance(Entity))
    {
        return EEntityType::Prefab;
    }
    if (Entity.HasComponent<CDirectionalLightComponent>() || Entity.HasComponent<CSkyLightComponent>() || Entity.HasComponent<CPointLightComponent>()
        || Entity.HasComponent<CSpotLightComponent>())
    {
        return EEntityType::Light;
    }
    if (Entity.HasComponent<CCameraComponent>())
    {
        return EEntityType::Camera;
    }
    if (Entity.HasComponent<CTerrainComponent>())
    {
        return EEntityType::Terrain;
    }
    if (Entity.HasComponent<CStaticMeshComponent>())
    {
        return EEntityType::Mesh;
    }
    if (Entity.HasComponent<CAreaComponent>())
    {
        return EEntityType::Area;
    }
    return Entity.HasComponent<CSpriteComponent>() ? EEntityType::Sprite : EEntityType::Entity;
}

FStringView LEntityIconsLibrary::GetName(EEntityType Type)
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

FUIIcon LEntityIconsLibrary::GetIcon(EEntityType Type)
{
    switch (Type)
    {
    case EEntityType::Prefab: return EUIIcon::Layers;
    case EEntityType::Camera: return EUIIcon::Map;
    case EEntityType::Sprite: return EUIIcon::Image;
    default:                  return EUIIcon::Box;
    }
}

FColor LEntityIconsLibrary::GetColor(EEntityType Type)
{
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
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

bool LEntityIconsLibrary::IsPrefabInstance(FEntity Entity)
{
    const CPrefabLinkComponent* const Link = Entity.FindComponent<CPrefabLinkComponent>();
    return Link != nullptr && Link->Path.IsEmpty();
}
