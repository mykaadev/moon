#pragma once

#include "Core/CoreMinimal.h"

// An area as a flat capsule in a terrain's space
struct FAreaCapsule final
{
    /** The center of the round end at the area's entity, in centimeters */
    FVector2 Start;

    /** The center of the other round end, in centimeters; Start again for a circle */
    FVector2 End;

    /** The radius of the round ends, or half the strip's width, in centimeters */
    float Radius = 0.0f;

    /** True when both are the same capsule */
    [[nodiscard]] bool operator==(const FAreaCapsule& Other) const = default;
};

// A rectangle of a terrain's samples
struct FTerrainRect final
{
    /** The first column and row */
    int32 Column = 0;
    int32 Row = 0;

    /** How many columns and rows there are */
    int32 Columns = 0;
    int32 Rows = 0;

    /** True when it holds no sample */
    [[nodiscard]] bool IsEmpty() const { return Columns <= 0 || Rows <= 0; }
};

// What a terrain brush does to the ground under it
enum class ETerrainBrush : uint8
{
    Raise,   // Pushes the ground up, or out along the way it faces
    Lower,   // Pulls the ground down, or in
    Smooth,  // Evens out bumps
    Flatten, // Moves the ground onto the plane where the stroke began
    Noise,   // Adds bumps
    Erase,   // Takes the sculpt away, back to the height image
    Paint,   // Covers the ground with one of the terrain's surfaces
    Unpaint, // Takes paint off, back to what the terrain shows without it
};

// Which way a brush moves the ground
enum class ETerrainPush : uint8
{
    Up,     // Straight up and down, so the ground stays free of overhangs
    Normal, // The way the ground under the brush faces, so a cliff can lean
};

// A brush: what it does, how large it is and how hard it works
struct FTerrainBrush final
{
    /** What it does */
    ETerrainBrush Kind = ETerrainBrush::Raise;

    /** Which way it moves the ground */
    ETerrainPush Push = ETerrainPush::Up;

    /** How far it reaches, in centimeters */
    float Radius = 1000.0f;

    /** How hard it works, from 0 to 1: at 1, Raise moves the ground by the radius each second */
    float Strength = 0.4f;

    /** The share of the radius over which it fades out, from 0 for a hard edge to 1 */
    float Falloff = 0.7f;

    /** The size of the bumps of Noise, in centimeters */
    float NoiseScale = 800.0f;

    /** The surface that Paint covers the ground with, counted from 0 */
    int32 Surface = 0;

    /** Paint works only on ground from X to Y degrees steep: 0 is flat, 90 a wall */
    FVector2 Slope = FVector2(0.0f, 90.0f);
};

// One touch of a brush
struct FTerrainStamp final
{
    /** The middle of the brush, in the terrain's space */
    FVector Center;

    /** A point of the plane that Flatten moves the ground onto, and the way the plane faces */
    FVector PlanePoint;
    FVector PlaneNormal = FVector::Up();

    /** How long the brush works, in seconds */
    float Time = 0.1f;

    /** Sets the bumps of Noise apart from those of other strokes */
    uint64 Seed = 0;
};
