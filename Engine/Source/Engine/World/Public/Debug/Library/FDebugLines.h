#pragma once

#include "CoreMinimal.h"
#include "Debug/DebugTypes.h"

// Builds 3D shapes out of lines for debug drawing, such as a collider or a bounds box, added to
// a list of shapes that the renderer draws through the scene's camera:
//
//     TArray<FDebugShape> Lines;
//     FDebugLines::AddBox(Lines, FColor::White(), Center, Size, Rotation);
class FDebugLines final
{
public: // Functions
    FDebugLines() = delete;

    /** Adds the line from From to To, Thickness pixels wide */
    static void AddLine(TArray<FDebugShape>& Out, FColor Color, const FVector& From, const FVector& To, float Thickness = 1.0f);

    /** Adds a line from each of Points to the next, and from the last back to the first, Thickness pixels wide */
    static void AddLoop(TArray<FDebugShape>& Out, FColor Color, TArrayView<const FVector> Points, float Thickness = 1.0f);

    /** Adds the three edges of the triangle A, B, C */
    static void AddTriangle(
        TArray<FDebugShape>& Out, FColor Color, const FVector& A, const FVector& B, const FVector& C);

    /** Adds a circle of Radius around Center, across the axes A and B */
    static void AddCircle(TArray<FDebugShape>& Out, FColor Color, const FVector& Center, const FVector& A,
        const FVector& B, float Radius);

    /** Adds the twelve edges of a box of Size around Center, turned by Rotation */
    static void AddBox(
        TArray<FDebugShape>& Out, FColor Color, const FVector& Center, const FVector& Size, const FQuat& Rotation);

    /** Adds three circles of Radius around Center, across the axes of Rotation */
    static void AddSphere(
        TArray<FDebugShape>& Out, FColor Color, const FVector& Center, const FQuat& Rotation, float Radius);

    /** Adds a capsule of Radius whose ends' centers are Start and End, as a sphere at each end and four lines between; one sphere when they meet */
    static void AddCapsule(TArray<FDebugShape>& Out, FColor Color, const FVector& Start, const FVector& End,
        const FQuat& Rotation, float Radius);
};
