#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Strings/Types/FName.h"

// One color of a view's legend and what it means, such as green for "0" stops from middle gray
struct FDebugLegendEntry final
{
    /** A white swatch without a meaning yet */
    FDebugLegendEntry() = default;

    /** InColor and what it means */
    FDebugLegendEntry(FColor InColor, FStringView InLabel)
        : Color(InColor)
        , Label(InLabel)
    {
    }

    /** The swatch's color */
    FColor Color = FColor::White();

    /** What the color means, such as "+2" or "4 layers" */
    FString Label;
};

// A type of debug drawing that people switch on and off, such as colliders
struct FDebugCategory final
{
    /** A category without a name yet */
    FDebugCategory() = default;

    /** A category with its name, its name in menus, its menu group and the color of its shapes */
    FDebugCategory(FName InName, FStringView InLabel, FStringView InGroup, FColor InColor = FColor::White())
        : Name(InName)
        , Label(InLabel)
        , Group(InGroup)
        , Color(InColor)
    {
    }

    /** The name the console and the debug.Show setting use, such as "colliders" */
    FName Name;

    /** The name in menus, such as "Static Colliders" */
    FString Label;

    /** The menu group, such as "Physics" or "Gameplay" */
    FString Group;

    /** The color its shapes are drawn in */
    FColor Color = FColor::White();

    /** True for a mode: switching it on switches the other modes off, and it is never saved */
    bool bMode = false;

    /** A mode's place in the editor's Show menu, from 1 at the top; 0 puts it under Other Modes */
    int32 MenuOrder = 0;

    /** True for a category of collision shapes, which the Collision toggle shows together */
    bool bCollision = false;

    /** The colors its view draws and what each means; empty for none */
    TArray<FDebugLegendEntry> Legend;
};

// The types of debug shape
enum class EDebugShape : uint8
{
    Line,   // From one point to another
    Circle, // Around a point, on the 2D plane
    Box,    // A rectangle around a point, turned with a rotation, on the 2D plane
    Text,   // Words at a point, the same size on screen at any zoom
    Line3D,  // From one point to another in the 3D world, seen through the scene's camera
    Arrow3D, // The same with a solid head at its end
    Point3D, // A round dot at a point in the 3D world, seen through the scene's camera
};

// How the head of an arrow looks. The sizes are as many times the width of the arrow's line, so the head grows with it
struct FDebugArrowHead final
{
    /** How long it is; 0 for a plain line. A short arrow has a smaller head */
    float Length = 4.3f;

    /** How wide it is */
    float Width = 4.6f;

    /** How round its corners are; 0 for sharp ones */
    float Round = 0.3f;
};

// How a shape of LDrawDebugLibrary looks and how long it stays. A color alone is a style too
struct FDebugStyle final
{
    /** The look of every other debug shape */
    FDebugStyle() = default;

    /** The same in InColor, for InSeconds */
    FDebugStyle(FColor InColor, float InSeconds = 0.0f)
        : Color(InColor),
          Seconds(InSeconds)
    {
    }

    /** The color; when unset that of the category, or one for each kind of shape */
    TOptional<FColor> Color;

    /** Seconds of game time it stays for; 0 keeps it until the next step */
    float Seconds = 0.0f;

    /** The category that has to be on, such as "ai.paths"; empty to show it always */
    FStringView Category;

    /** How wide the lines are, in pixels; 2.5 when unset, and 3.5 for an arrow */
    TOptional<float> Thickness;

    /** The head of an arrow */
    FDebugArrowHead Head;

    /** How large a dot is, in pixels */
    float PointSize = 10.0f;

    /** How many straight pieces a circle is made of; fewer look rougher and cost less */
    int32 Segments = 48;

    /** How long the arrow is that shows which way the surface faces where a trace hit, in centimeters; 0 for none */
    float NormalLength = 40.0f;

    /** How much shows of the way that a trace did not reach, from 0 to 1 */
    float RestOpacity = 0.33f;

    /** True to show a 3D shape through the scene's surfaces */
    bool bOnTop = false;
};

// Where a trace, such as a ray, hit something
struct FDebugTraceHit final
{
    /** A trace that hit nothing */
    FDebugTraceHit() = default;

    /** A hit at InPoint, where the surface faces InNormal */
    FDebugTraceHit(const FVector& InPoint, const FVector& InNormal)
        : Point(InPoint),
          Normal(InNormal),
          bHit(true)
    {
    }

    /** Where it hit, in centimeters in the world */
    FVector Point;

    /** The direction the surface faces there, of length 1 */
    FVector Normal;

    /** False when it hit nothing */
    bool bHit = false;
};

// A shape to draw over the world, in world space
struct FDebugShape final
{
    /** Which type of shape */
    EDebugShape Type = EDebugShape::Line;

    /** A line's start, or the center of a circle or a box */
    FVector From;

    /** The end of a line or an arrow */
    FVector To;

    /** A circle's radius, in centimeters */
    float Radius = 0.0f;

    /** The width of its lines, or a 3D point's side, in pixels */
    float Thickness = 2.5f;

    /** An arrow's head */
    FDebugArrowHead Head;

    /** True when a 3D shape shows through the scene's surfaces */
    bool bOnTop = false;

    /** A box's size, in centimeters: X along its facing, Y across */
    FVector2 Size;

    /** A box's facing */
    FQuat Rotation = FQuat::Identity();

    /** A text's words */
    FString Text;

    /** Seconds it stays for after this step; 0 keeps it until the next step */
    float SecondsLeft = 0.0f;

    /** Its category's color */
    FColor Color = FColor::White();
};
