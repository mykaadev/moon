#pragma once

#include "Blockout/Types/BlockoutForms.h"
#include "Blockout/Types/BlockoutTypes.h"
#include "BlockoutEditor/BlockoutPanel/Types/BlockoutPanelTypes.h"
#include "BlockoutEditor/BlockoutPanel/Types/FBlockoutSettings.h"
#include "Core/CoreMinimal.h"
#include "Core/Reflection/Types/TAnyOf.h"
#include "World/Types/FEntity.h"

// The flat grid that a shape is drawn on
struct FBlockoutGround final
{
    /** A place of the grid, in the world */
    FVector Origin;

    /** Its directions, and the way it faces; X and Y turn as those of the world do */
    FVector X = FVector::Forward();
    FVector Y = FVector::Right();
    FVector Up = FVector::Up();

    /** How a new entity on it is turned */
    FQuat Rotation = FQuat::Identity();

    /** The blockout mesh it lies on; invalid for other surfaces */
    FEntity Entity;
};

// A shape that is being drawn
struct FBlockoutDraft final
{
    /** How far it has come */
    EBlockoutStage Stage = EBlockoutStage::None;

    /** What it is drawn on */
    FBlockoutGround Ground;

    /** Two corners across from each other on the ground, or all corners of an outline */
    TArray<FVector2> Corners;

    /** How far it goes up; below 0 into the ground */
    float Height = 0.0f;

    /** The height the mouse was at when the ground was done, which counts as 0, and the direction it is measured in */
    TOptional<float> HeightStart;
    FVector HeightAxis;
};

// The parts of a blockout mesh that are selected, or under the mouse
struct FBlockoutParts final
{
    /** The mesh */
    FEntity Entity;

    /** The parts, by their number in its solid; only those of the kind that is worked on */
    TArray<int32> Faces;
    TArray<FBlockoutEdge> Edges;
    TArray<int32> Points;

    /** Where the mouse meets them, in the world */
    FVector Location;

    /** True without any part */
    [[nodiscard]] bool IsEmpty() const { return Faces.IsEmpty() && Edges.IsEmpty() && Points.IsEmpty(); }
};

// What the Blockout panel keeps
struct FBlockoutPanelData final
{
    /** What the left button does */
    EBlockoutAction Action = EBlockoutAction::Select;
    EBlockoutPart Part = EBlockoutPart::Object;
    EBlockoutResult Result = EBlockoutResult::New;

    /** The form that is drawn, with its values */
    TAnyOf<FBlockoutForm> Form = FBlockoutBox();

    /** What new shapes are made with */
    FBlockoutSettings Settings;

    /** The shape being drawn */
    FBlockoutDraft Draft;

    /** Where the next corner would go */
    TOptional<FVector> Next;

    /** The selected blockout mesh, whose sides show while one works on parts */
    FEntity Main;

    /** The selected parts, and those under the mouse */
    FBlockoutParts Selected;
    FBlockoutParts Hover;

    /** Where Slice would cut the mesh of Hover: a place and a direction in its space */
    TOptional<FVector> SlicePoint;
    FVector SliceNormal;

    /** Whether the left button was held in the last frame, while the ground of a shape was drawn */
    bool bDraftHeld = false;
};
