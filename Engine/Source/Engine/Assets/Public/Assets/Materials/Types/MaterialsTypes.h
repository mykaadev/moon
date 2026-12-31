#pragma once

#include "Core/CoreMinimal.h"

// What a surface is made of, which says how light passes it
enum class EMaterialKind : uint8
{
    Solid, // Nothing shows through
    Glass, // What lies behind shows through, tinted by the color
    Water, // Waves, and what lies below fades into the color with depth
};

// What holds for all materials of one kind
struct FMaterialKindRules final
{
    /** Light passes through, so it casts no shadow, closes no shape, and is drawn after all that is solid */
    bool bSeeThrough = false;

    /** Several of them show through each other, so each placed mesh is drawn in its turn, the farthest first */
    bool bSorted = false;

    /** Nodes can make it */
    bool bGraphs = false;
};

// Which sides of its triangles a surface shows
enum class EMaterialSides : uint8
{
    Mesh,  // Those that the mesh's own material shows
    Front, // The front alone, as for all that is closed
    Both,  // Both, each lit from where it faces, as for cloth and paper
    Alike, // Both, the back lit like the front, as for leaves and grass
};

// Where the wind finds something held
enum class EWindHold : uint8
{
    Ground, // It stands on its origin and bends: the higher a point is, the further it moves
    Top, // It hangs from its origin, and swings as one piece
};

// How the wind moves a mesh, or a part of it
struct MSTRUCT(DisplayName("Softness")) FWindSway final
{
    /** How many degrees each meter of it bends in a breeze of 500 centimeters a second, or how far it swings out when it hangs;
     * 0 to stand still */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(360.0f), Units("\xC2\xB0"),
        Tooltip("How many degrees each meter of it bends in a breeze of 500 cm/s: 2 for a tree, 45 for tall grass. For what hangs, "
                "how many degrees it swings out. Needs a Wind in the scene"))
    float Bend = 0.0f;

    /** Where it is held */
    MPROPERTY(EditAnywhere,
        Tooltip("Ground is for what stands on its origin and bends, such as grass and trees. Top is for what hangs from its "
                "origin and swings as one piece, such as a sign on a chain"))
    EWindHold HeldAt = EWindHold::Ground;

    /** How often it swings back and forth in a second */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(10.0f), Tooltip("How often it swings in a second: 0.3 for a tree, 1 for grass"))
    float Swings = 0.5f;

    /** How far its leaves shake in the same breeze, in centimeters */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(100.0f), Units("cm"),
        Tooltip("How far its leaves shake on top of that, each in its own way, such as 1. Leaves are the parts that show both sides or are cut out"))
    float Flutter = 0.0f;

    /** True when the wind moves it at all */
    [[nodiscard]] bool Sways() const { return Bend > 0.0f || Flutter > 0.0f; }

    /** True when both move the same way */
    [[nodiscard]] bool operator==(const FWindSway& Other) const = default;
};

// What water looks like
struct MSTRUCT(DisplayName("Water Look")) FWaterLook final
{
    /** How deep one sees into it: at this depth about a third of the light of the ground is left */
    MPROPERTY(EditAnywhere, ClampMin(1.0f), Units("cm"),
        Tooltip("How deep one sees into it. Small for a muddy river, large for a clear lake"))
    float Clearness = 300.0f;

    /** How high its largest waves are */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"), Tooltip("How high the largest waves are. They only tilt the surface"))
    float WaveHeight = 4.0f;

    /** How long its largest waves are; smaller ones ride on them */
    MPROPERTY(EditAnywhere, ClampMin(1.0f), Units("cm"), Tooltip("How long the largest waves are. Smaller ones ride on them"))
    float WaveLength = 250.0f;

    /** How fast it flows along the texture's V, which is down a river */
    MPROPERTY(EditAnywhere, Units("cm/s"), Tooltip("How fast it flows down a river. 0 for a lake"))
    float Flow = 0.0f;

    /** How deep it is where foam at the shore ends; 0 for no foam */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"),
        Tooltip("Foam covers water less deep than this, and water that falls. 0 for no foam"))
    float Foam = 25.0f;

    /** True when both look the same */
    [[nodiscard]] bool operator==(const FWaterLook& Other) const = default;
};
