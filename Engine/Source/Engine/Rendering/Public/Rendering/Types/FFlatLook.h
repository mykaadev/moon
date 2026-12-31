#pragma once

#include "Core/CoreMinimal.h"

// How triangles or tiles of a 2D scene look besides their texture
struct FFlatLook final
{
    /** The texture that holds their bumps, which light shades; null for flat ones */
    const class ATextureAsset* NormalMap = nullptr;

    /** True when the lights of the scene light them */
    bool bLit = false;

    /** True to add their light to what is there, as fire does */
    bool bAdds = false;

    /** How thick the fog before them is, from FFlatFog::GetThickness; 0 for none */
    float Fog = 0.0f;
};
