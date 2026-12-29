#pragma once

#include "Core/CoreMinimal.h"
#include "World/Debug/Types/DebugTypes.h"

// Draws simple shapes over a world to show what code does, such as LDrawDebugLibrary::Line(World, From, To). They stay until the next
// fixed step, or for the seconds of their style. Shipping builds draw none
class LDrawDebugLibrary final
{
public: // Functions
    LDrawDebugLibrary() = delete;

    /** Draws a line from From to To */
    static void Line(class MWorld& World, const FVector& From, const FVector& To, const FDebugStyle& Style = FDebugStyle());

    /** Draws an arrow from From to To; nothing when both are the same place */
    static void Arrow(class MWorld& World, const FVector& From, const FVector& To, const FDebugStyle& Style = FDebugStyle());

    /** Draws a dot at At */
    static void Point(class MWorld& World, const FVector& At, const FDebugStyle& Style = FDebugStyle());

    /** Draws a trace, such as a ray, from From to To: a dot and the way the surface faces where it hit, and the rest of the way faint */
    static void Trace(class MWorld& World, const FVector& From, const FVector& To, const FDebugTraceHit& Hit,
        const FDebugStyle& Style = FDebugStyle());

    /** Draws a circle of Radius around Center that faces Facing */
    static void Circle(class MWorld& World, const FVector& Center, const FVector& Facing, float Radius,
        const FDebugStyle& Style = FDebugStyle());

    /** Draws a ball of Radius around Center as three circles */
    static void Sphere(class MWorld& World, const FVector& Center, float Radius, const FDebugStyle& Style = FDebugStyle());

    /** Draws the edges of a box of Size around Center, turned by Rotation */
    static void Box(class MWorld& World, const FVector& Center, const FVector& Size, const FQuat& Rotation,
        const FDebugStyle& Style = FDebugStyle());

    /** Draws a capsule of Radius between Start and End, the middles of its round ends */
    static void Capsule(class MWorld& World, const FVector& Start, const FVector& End, float Radius,
        const FDebugStyle& Style = FDebugStyle());

    /** Draws words centered on At, the same size at any distance; of Style the look of lines does not count */
    static void Text(class MWorld& World, const FVector& At, FStringView Words, const FDebugStyle& Style = FDebugStyle());

    /** Draws a line from From to To on the plane of a 2D game */
    static void Line2D(class MWorld& World, const FVector& From, const FVector& To, const FDebugStyle& Style = FDebugStyle());

    /** Draws a circle of Radius around Center on the plane of a 2D game */
    static void Circle2D(class MWorld& World, const FVector& Center, float Radius, const FDebugStyle& Style = FDebugStyle());

    /** Draws a box of Size around Center, facing Rotation, on the plane of a 2D game */
    static void Box2D(class MWorld& World, const FVector& Center, FVector2 Size, const FQuat& Rotation,
        const FDebugStyle& Style = FDebugStyle());

private:
    /** What keeps the shapes of World, when it keeps those of Style; null when nothing would show them */
    [[nodiscard]] static class SDebugDrawSubsystem* FindKeeper(class MWorld& World, const FDebugStyle& Style);

    /** The color that Style asks for, or else that of its category, or else Usual */
    [[nodiscard]] static FColor GetColor(const class SDebugDrawSubsystem& Keeper, const FDebugStyle& Style, FColor Usual);

    /** How wide Style asks the lines of a shape to be, in pixels */
    [[nodiscard]] static float GetThickness(const FDebugStyle& Style);

    /** Gives Parts, which make up one shape, to Keeper for as long as Style says */
    static void Keep(class SDebugDrawSubsystem& Keeper, const FDebugStyle& Style, TArray<FDebugShape> Parts);

    /** The same for a shape of the 2D plane, in the color Usual where Style and its category have none */
    static void Keep2D(class SDebugDrawSubsystem& Keeper, const FDebugStyle& Style, FDebugShape Shape, FColor Usual);
};
