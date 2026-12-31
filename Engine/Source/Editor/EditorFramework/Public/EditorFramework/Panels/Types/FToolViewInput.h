#pragma once

#include "Core/CoreMinimal.h"
#include "EditorFramework/Panels/Types/FToolViewHit.h"

// What the mouse does over the picture of the viewport in a frame, for a tool that works on the scene
struct FToolViewInput final
{
    /** The sight line under the mouse, in the shown world; its direction has a length of 1 */
    FVector RayStart;
    FVector RayDirection;

    /** True while the mouse is over the picture, and over nothing on top of it */
    bool bOver = false;

    /** True while the left button, pressed on the picture, is held, also once the mouse left it */
    bool bHeld = false;

    /** True in the frame in which that button goes down */
    bool bPressed = false;

    /** True while Shift is held */
    bool bShift = false;

    /** True while Ctrl is held */
    bool bCtrl = false;

    /** The steps in which places snap, in centimeters; 0 while that is off */
    float SnapStep = 0.0f;

    /** How long the frame is, in seconds */
    float DeltaTime = 0.0f;

    /** How many centimeters a pixel of the screen covers where the sight line starts, and how many more with each
     * centimeter along it */
    float PixelSize = 0.0f;
    float PixelGrowth = 0.0f;

    /** Finds what the sight line meets first; water lets it through. It looks through the scene, so ask only when needed */
    TFunction<TOptional<FToolViewHit>()> FindHit{};

    /** How far along the line from A to B, from 0 to 1, the place is that lies nearest to the sight line */
    [[nodiscard]] float FindNearest(const FVector& A, const FVector& B) const
    {
        // Both lines without what they have in common with the sight line leave a flat problem
        const FVector Way = B - A;
        const FVector From = A - RayStart;
        const FVector FlatWay = Way - RayDirection * FVector::DotProduct(Way, RayDirection);
        const FVector FlatFrom = From - RayDirection * FVector::DotProduct(From, RayDirection);
        const float Squared = FlatWay.LengthSquared();
        return Squared > 1.0e-6f ? LMathLibrary::Clamp(-FVector::DotProduct(FlatFrom, FlatWay) / Squared, 0.0f, 1.0f) : 0.0f;
    }

    /** Where the sight line meets the plane through Point that faces Normal; unset when it runs along it or away from it */
    [[nodiscard]] TOptional<FVector> FindOnPlane(const FVector& Point, const FVector& Normal) const
    {
        const float Toward = FVector::DotProduct(RayDirection, Normal);
        const float Distance = LMathLibrary::Abs(Toward) > 1.0e-4f ? FVector::DotProduct(Point - RayStart, Normal) / Toward : 0.0f;
        return Distance > 0.0f ? RayStart + RayDirection * Distance : TOptional<FVector>();
    }

    /** How many pixels of the screen lie between the mouse and Point */
    [[nodiscard]] float GetPixels(const FVector& Point) const
    {
        const float Along = LMathLibrary::Max(FVector::DotProduct(Point - RayStart, RayDirection), 0.0f);
        const float Size = LMathLibrary::Max(PixelSize + PixelGrowth * Along, 1.0e-6f);
        return (Point - (RayStart + RayDirection * Along)).Length() / Size;
    }
};
