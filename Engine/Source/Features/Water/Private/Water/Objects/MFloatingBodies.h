#pragma once

#include "Core/CoreMinimal.h"
#include "Water/Components/CFloatingComponent.h"
#include "Water/Types/WaterTypes.h"
#include "World/Types/TEntityFollower.h"

// Holds up what floats. The box around a body has a few points, each with its share of the weight, and water pushes each of them up by how far
// it is under. So a body that lies askew turns back, and waves and rivers carry it, with either physics
class MFloatingBodies final
{
public: // Functions
    /** Pushes each body with a Floating component of World through the next step of its physics, and fires the events of those that came into
     * Water or left it */
    void Update(class MWorld& World, const class SWaterSubsystem& Water, class MJobSystem* Jobs, float DeltaTime);

    /** Also pushes what lies still in the next step, since the water changed */
    void Wake() { bWakes = true; }

    /** Adds to Out each point that is under water, with a line as long as the push it gets */
    void AddDebugShapes(FColor Color, TArray<struct FDebugShape>& Out) const;

private: // Types
    /** The most points of a body: one in each eighth of its box */
    static constexpr int32 MaxPoints = 8;

    /** One body that floats */
    struct FFloat final
    {
        /** Its entity */
        FEntity Entity;

        /** Where it gets pushed, and how strongly */
        FVector Points[MaxPoints];
        FVector Forces[MaxPoints];
        int32 PointCount = 0;

        /** How fast the weight of the body would fall in a second, to draw the forces */
        float Weight = 0.0f;

        /** True while a part of it is under water, whether it was before, and whether that water has waves */
        bool bWet = false;
        bool bWasWet = false;
        bool bWaves = false;

        /** How it came into the water */
        FWaterTouch Touch;
    };

private: // Functions
    /** Works out the pushes that Float gets. Several threads run it, each for other bodies */
    void Push(FFloat& Float, const class MWorldSolids& Solids, const SWaterSubsystem& Water, float DeltaTime) const;

private: // Variables
    /** Each body that floats */
    TEntityFollower<FFloat, CFloatingComponent> Floats;

    /** The scene's gravity, along its plane in a 2D scene */
    FVector Gravity;

    /** True in a 2D scene seen from above, where all is on the surface */
    bool bFromAbove = false;

    /** True when what lies still is pushed too */
    bool bWakes = true;
};
