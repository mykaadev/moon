#pragma once

#include "Core/CoreMinimal.h"
#include "World/Debug/Types/DebugTypes.h"

// Builds the shapes that a subsystem or the editor shows in each frame, such as colliders. LDrawDebugLibrary draws one from anywhere
class LDebugLinesLibrary final
{
public: // Functions
    LDebugLinesLibrary() = delete;

    /** Adds the line from From to To, Thickness pixels wide */
    static void AddLine(TArray<FDebugShape>& Out, FColor Color, const FVector& From, const FVector& To, float Thickness = DefaultThickness);

    /** Adds an arrow with a solid head from From to To, its line Thickness pixels wide; nothing when both are the same place */
    static void AddArrow(TArray<FDebugShape>& Out, FColor Color, const FVector& From, const FVector& To, float Thickness = ArrowThickness,
        const FDebugArrowHead& Head = FDebugArrowHead());

    /** Adds a dot of Size pixels at At */
    static void AddPoint(TArray<FDebugShape>& Out, FColor Color, const FVector& At, float Size);

    /** Adds a line from each of Points to the next, and from the last back to the first */
    static void AddLoop(TArray<FDebugShape>& Out, FColor Color, TArrayView<const FVector> Points, float Thickness = DefaultThickness);

    /** Adds the three edges of the triangle A, B, C */
    static void AddTriangle(
        TArray<FDebugShape>& Out, FColor Color, const FVector& A, const FVector& B, const FVector& C);

    /** Adds a circle of Radius around Center, across the axes A and B, made of Segments straight pieces */
    static void AddCircle(TArray<FDebugShape>& Out, FColor Color, const FVector& Center, const FVector& A,
        const FVector& B, float Radius, float Thickness = DefaultThickness, int32 Segments = DefaultSegments);

    /** Adds the twelve edges of a box of Size around Center, turned by Rotation */
    static void AddBox(
        TArray<FDebugShape>& Out, FColor Color, const FVector& Center, const FVector& Size, const FQuat& Rotation,
        float Thickness = DefaultThickness);

    /** Adds three circles of Radius around Center, across the axes of Rotation */
    static void AddSphere(
        TArray<FDebugShape>& Out, FColor Color, const FVector& Center, const FQuat& Rotation, float Radius,
        float Thickness = DefaultThickness, int32 Segments = DefaultSegments);

    /** Adds a capsule of Radius between Start and End: a ring and two half circles at each end, and four lines */
    static void AddCapsule(TArray<FDebugShape>& Out, FColor Color, const FVector& Start, const FVector& End,
        const FQuat& Rotation, float Radius, float Thickness = DefaultThickness, int32 Segments = DefaultSegments);

private:
    /** Adds the first Pieces of the Segments pieces that AddCircle makes a circle of */
    static void AddArc(TArray<FDebugShape>& Out, FColor Color, const FVector& Center, const FVector& A, const FVector& B,
        float Radius, float Thickness, int32 Pieces, int32 Segments);

public: // Constants
    /** How wide the lines of debug shapes and those of arrows are, in pixels, where nothing else is asked for */
    static constexpr float DefaultThickness = 2.5f;
    static constexpr float ArrowThickness = 3.5f;

    /** The straight pieces that a circle is made of, where nothing else is asked for */
    static constexpr int32 DefaultSegments = 48;
};
