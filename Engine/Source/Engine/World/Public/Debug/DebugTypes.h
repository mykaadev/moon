#pragma once

#include "CoreMinimal.h"
#include "Strings/FName.h"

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

// A type of debug drawing that people switch on and off, such as the colliders, or a game's AI
// paths. A mode is a whole way of drawing the view, such as unlit or wireframe: one mode is on
// at a time, and choosing one switches the others off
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

    /** The name that the console and the setting debug.Show use, such as "colliders" or "ai.paths"; a literal or a constant, as the name views its text */
    FName Name;

    /** The name in menus, such as "Static Colliders" */
    FString Label;

    /** The menu group, such as "Physics" or "Gameplay" */
    FString Group;

    /** The color its shapes are drawn in */
    FColor Color = FColor::White();

    /** True for a mode: switching it on switches the other modes off, and it is never saved */
    bool bMode = false;

    /** A mode's place on the editor viewport's bar, from 1 at the left; 0 keeps it off the bar */
    int32 BarOrder = 0;

    /** True for a category of collision shapes, which the editor's Collision toggle shows and hides together */
    bool bCollision = false;

    /** The colors its view draws and what each means, shown under its label while it is on; empty for none */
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
    Point3D, // A square of pixels at a point in the 3D world, seen through the scene's camera
};

// A shape to draw over the world, in world space
struct FDebugShape final
{
    /** Which type of shape */
    EDebugShape Type = EDebugShape::Line;

    /** A line's start, or the center of a circle or a box */
    FVector From;

    /** A line's end */
    FVector To;

    /** A circle's radius, in centimeters */
    float Radius = 0.0f;

    /** A 3D line's width, or a 3D point's side, in pixels */
    float Thickness = 1.0f;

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
