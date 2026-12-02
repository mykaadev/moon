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

    /** A box's size, in centimeters: X along its facing, Y across */
    FVector2 Size{};

    /** A box's facing */
    FQuat Rotation = FQuat::Identity();

    /** Its category's color */
    FColor Color = FColor::White();
};
