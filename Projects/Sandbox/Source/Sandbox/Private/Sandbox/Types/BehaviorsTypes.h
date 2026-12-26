#pragma once

#include "Core/CoreMinimal.h"

// The body each copy of a Stress Grid gets, if any
enum class EStressBodies : uint8
{
    None,   // No body: the copies only draw
    Body2D, // A dynamic square in the XY plane, of the grid's Body Size
    Body3D, // A dynamic body shaped by the copy's mesh
};
