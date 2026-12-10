#pragma once

#include "CoreMinimal.h"
#include "UI/UITypes.h"
#include "World/MEntity.h"

// The icon and the color that say what an entity is, from its main component: a prefab instance,
// a light, a camera, a mesh, terrain, an area or a sprite. Each tool draws an entity with these
class FEntityIcons final
{
public: // Constants
    /** Lights: directional, point, spot and sky */
    static constexpr FColor LightColor = FColor::FromHex(0xF2CC8F);

    /** Cameras */
    static constexpr FColor CameraColor = FColor::FromHex(0xC2A6F4);

    /** Terrain */
    static constexpr FColor TerrainColor = FColor::FromHex(0xA9D18E);

    /** Areas that shape terrain */
    static constexpr FColor AreaColor = FColor::FromHex(0xF2A27E);

    /** Any other entity */
    static constexpr FColor OtherColor = FColor::FromHex(0xC5CAD3);

public: // Functions
    FEntityIcons() = delete;

    /** The icon of Entity's main component */
    [[nodiscard]] static EUIIcon GetIcon(MEntity Entity);

    /** The color of Entity's main component; it stays the same while the entity is selected */
    [[nodiscard]] static FColor GetColor(MEntity Entity);

    /** Whether Entity is the root of a placed prefab instance */
    [[nodiscard]] static bool IsPrefabInstance(MEntity Entity);
};
