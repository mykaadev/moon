#pragma once

#include "Core/CoreMinimal.h"

// What the left button does in Blockout mode
enum class EBlockoutAction : uint8
{
    Select,  // Selects and drags parts of a blockout mesh
    Shape,   // Draws a form
    Outline, // Draws an outline, corner by corner
    Slice,   // Cuts the faces around a side in two
};

// Which parts of a blockout mesh the mouse takes
enum class EBlockoutPart : uint8
{
    Object, // The whole entity, with the gizmo as outside the mode
    Face,
    Edge,
    Point,
};

// What becomes of a shape once it is drawn
enum class EBlockoutResult : uint8
{
    New,  // An entity of its own
    Join, // A part of the mesh it was drawn on
    Cut,  // A hole in every blockout mesh it reaches into
};

// How far the drawing of a shape has come
enum class EBlockoutStage : uint8
{
    None,
    Ground, // What it covers on the surface it is drawn on
    Height, // How far it goes up from there, or down
};
