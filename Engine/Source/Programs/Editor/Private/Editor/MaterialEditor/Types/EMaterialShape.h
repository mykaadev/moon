#pragma once

#include "Core/CoreMinimal.h"

// What a material is shown on
enum class EMaterialShape : uint8
{
    Sphere,
    Cube,
    Plane,
    Cylinder,
    Mesh, // A mesh of the project
};
