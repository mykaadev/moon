#pragma once

#include "CoreMinimal.h"

// A kind of debug drawing that people switch on and off, such as the colliders, or a game's AI
// paths
struct FDebugCategory final
{
    /** The name that the console and the setting debug.Show use, such as "colliders" or "ai.paths" */
    FString Name;

    /** The name in menus, such as "Static Colliders" */
    FString Label;

    /** The menu group, such as "Physics" or "Gameplay" */
    FString Group;

    /** The color its shapes are drawn in */
    FColor Color = FColor::White();
};

// The kinds of debug shape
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
    /** Which kind of shape */
    EDebugShape Kind = EDebugShape::Line;

    /** A line's start, or the center of a circle or a box */
    FVector From{};

    /** A line's end */
    FVector To{};

    /** A circle's radius, in centimeters */
    float Radius = 0.0f;

    /** A 3D line's width, or a 3D point's side, in pixels */
    float Thickness = 1.0f;

    /** True when a 3D shape shows through the scene's surfaces */
    bool bOnTop = false;

    /** A box's size, in centimeters: X along its facing, Y across */
    FVector2 Size{};

    /** A box's facing */
    FQuat Rotation = FQuat::Identity();

    /** A text's words */
    FString Text{};

    /** Seconds it stays for after this step; 0 keeps it until the next step */
    float SecondsLeft = 0.0f;

    /** Its category's color */
    FColor Color = FColor::White();
};
