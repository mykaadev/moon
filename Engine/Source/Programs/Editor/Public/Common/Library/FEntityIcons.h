#pragma once

#include "CoreMinimal.h"
#include "UI/UITypes.h"
#include "World/MEntity.h"

// What an entity is, from its main component; the first that matches wins
enum class EEntityKind : uint8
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

// The kind, name, icon and color that say what an entity is. Each tool draws and filters entities with these
class FEntityIcons final
{
public: // Constants
    /** Every kind, in the order menus list them */
    static constexpr EEntityKind Kinds[] = {EEntityKind::Prefab, EEntityKind::Light, EEntityKind::Camera, EEntityKind::Terrain,
        EEntityKind::Mesh, EEntityKind::Area, EEntityKind::Sprite, EEntityKind::Entity};

public: // Functions
    FEntityIcons() = delete;

    /** The kind of Entity's main component */
    [[nodiscard]] static EEntityKind GetKind(MEntity Entity);

    /** The kind's name, as the Outliner's Type column and its filters show it */
    [[nodiscard]] static FStringView GetName(EEntityKind Kind);

    /** The kind's icon */
    [[nodiscard]] static EUIIcon GetIcon(EEntityKind Kind);

    /** The kind's color; it stays the same while the entity is selected */
    [[nodiscard]] static FColor GetColor(EEntityKind Kind);

    /** The icon of Entity's main component */
    [[nodiscard]] static EUIIcon GetIcon(MEntity Entity) { return GetIcon(GetKind(Entity)); }

    /** The color of Entity's main component */
    [[nodiscard]] static FColor GetColor(MEntity Entity) { return GetColor(GetKind(Entity)); }

    /** Whether Entity is the root of a placed prefab instance */
    [[nodiscard]] static bool IsPrefabInstance(MEntity Entity);
};
