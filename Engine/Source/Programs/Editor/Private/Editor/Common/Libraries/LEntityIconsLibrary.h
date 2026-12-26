#pragma once

#include "Core/CoreMinimal.h"
#include "UI/Types/UITypes.h"
#include "World/Types/FEntity.h"

// What an entity is, from its main component; the first that matches wins
enum class EEntityType : uint8
{
    Prefab,  // The root of a placed prefab instance
    Light,   // A directional, point, spot or sky light
    Camera,  // A camera
    Terrain, // Terrain
    Mesh,    // A mesh
    Area,    // An area that cuts a hole in terrain
    Sprite,  // A sprite
    Entity,  // Anything else
};

// The type, name, icon and color that say what an entity is
class LEntityIconsLibrary final
{
public: // Constants
    /** Every type, in the order menus list them */
    static constexpr EEntityType AssetTypes[] = {EEntityType::Prefab, EEntityType::Light, EEntityType::Camera, EEntityType::Terrain,
        EEntityType::Mesh, EEntityType::Area, EEntityType::Sprite, EEntityType::Entity};

public: // Functions
    LEntityIconsLibrary() = delete;

    /** The type of Entity's main component */
    [[nodiscard]] static EEntityType GetType(FEntity Entity);

    /** The type's name, as the Outliner's Type column and its filters show it */
    [[nodiscard]] static FStringView GetName(EEntityType Type);

    /** The type's icon */
    [[nodiscard]] static FUIIcon GetIcon(EEntityType Type);

    /** The type's color; it stays the same while the entity is selected */
    [[nodiscard]] static FColor GetColor(EEntityType Type);

    /** The icon of Entity's main component */
    [[nodiscard]] static FUIIcon GetIcon(FEntity Entity) { return GetIcon(GetType(Entity)); }

    /** The color of Entity's main component */
    [[nodiscard]] static FColor GetColor(FEntity Entity) { return GetColor(GetType(Entity)); }

    /** Whether Entity is the root of a placed prefab instance */
    [[nodiscard]] static bool IsPrefabInstance(FEntity Entity);
};
