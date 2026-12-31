#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Math/Types/FLinearColor.h"
#include "World/Types/FScenePlane.h"

// The fog of a 2D scene. What lies behind the plane is in it, and the farther away the more. What is on the plane or before it is clear, seen
// from the side; seen from above, the fog lies on the ground, so all that is low is in it
struct FFlatFog final
{
public: // Functions
    /** The fog of View, whose scene is on Plane; unset in a 3D scene, and for a view that does not show the scene as a player sees it */
    [[nodiscard]] static TOptional<FFlatFog> Find(const struct FSceneView& View, const FScenePlane& Plane);

    /** How thick the fog is before what lies Depth off the plane, where it is thickest: 0 lets all through, 1 about a third. Depths that look
     * the same give the same, so that they are drawn as one */
    [[nodiscard]] float GetThickness(float Depth) const;

    /** True when it gets thinner toward the top of the picture */
    [[nodiscard]] bool IsThinner() const { return Plane.Plane == EScenePlane::Side; }

public: // Variables
    /** The plane of the scene */
    FScenePlane Plane;

    /** How much thicker each centimeter makes it */
    float Density = 0.0f;

    /** The height in the world where it starts to thin out, and over how many centimeters it thins to about a third */
    float Base = 0.0f;
    float Height = 1000.0f;

    /** The share of light that it sends on, per color */
    FLinearColor Color;

    /** True when lamps glow in it, and shadows cut beams out of it */
    bool bLightShafts = true;
};
