#pragma once

#include "CoreMinimal.h"
#include "UI/UITypes.h"
#include "World/MEntity.h"

// What an entity is, from its main component; the first that matches wins
enum class EEntityType : uint8
{
    Prefab,  // The root of a placed prefab instance
    Light,   // A directional, point, spot or sky light
    Camera,  // A camera
    Terrain, // Terrain
    Mesh,    // A mesh or a scatter of meshes
    Area,    // An area that shapes terrain
    Sprite,  // A sprite
    Entity,  // Anything else
};

// The type, name, icon and color that say what an entity is. Each tool draws and filters entities with these
class FEntityIcons final
{
public: // Constants
    /** Every type, in the order menus list them */
    static constexpr EEntityType AssetTypes[] = {EEntityType::Prefab, EEntityType::Light, EEntityType::Camera, EEntityType::Terrain,
        EEntityType::Mesh, EEntityType::Area, EEntityType::Sprite, EEntityType::Entity};

public: // Functions
    FEntityIcons() = delete;

    /** The type of Entity's main component */
    [[nodiscard]] static EEntityType GetType(MEntity Entity);

    /** The type's name, as the Outliner's Type column and its filters show it */
    [[nodiscard]] static FStringView GetName(EEntityType Type);

    /** The type's icon */
    [[nodiscard]] static EUIIcon GetIcon(EEntityType Type);

    /** The type's color; it stays the same while the entity is selected */
    [[nodiscard]] static FColor GetColor(EEntityType Type);

    /** The icon of Entity's main component */
    [[nodiscard]] static EUIIcon GetIcon(MEntity Entity) { return GetIcon(GetType(Entity)); }

    /** The color of Entity's main component */
    [[nodiscard]] static FColor GetColor(MEntity Entity) { return GetColor(GetType(Entity)); }

    /** Whether Entity is the root of a placed prefab instance */
    [[nodiscard]] static bool IsPrefabInstance(MEntity Entity);
};
