#pragma once

#include "CoreMinimal.h"

// The 2D plane of a scene
enum class EScenePlane : uint8
{
    TopDown, // the world's XY plane, seen from above
    Side,    // the world's YZ plane, seen from the front
};

// How a body moves
enum class EBody2DType : uint8
{
    Static,    // Never moves; others bump into it, such as walls
    Kinematic, // Moves at its velocity, pushes dynamic bodies, and nothing pushes it back
    Dynamic,   // Moves at its velocity, and bounces off what it touches
};

// The shape of a collider
enum class ECollider2DShape : uint8
{
    Circle, // A circle of Radius
    Box,    // A rectangle of Size
};
