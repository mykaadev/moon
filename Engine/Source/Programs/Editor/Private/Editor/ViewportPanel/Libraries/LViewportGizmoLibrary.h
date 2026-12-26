#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/ViewportPanel/Types/ViewportPanelTypes.h"
#include "Rendering/Types/FCameraView.h"

// The math of the move, rotate and scale gizmos over a camera's view, in picture pixels
class LViewportGizmoLibrary final
{
public: // Functions
    LViewportGizmoLibrary() = delete;

    /** The gizmo on an entity at World, with handles on world or local axes; HandlePixels long */
    [[nodiscard]] static FGizmoFrame MakeFrame(const FCameraView& Camera, FVector2 PictureSize, const FTransform& World,
        EGizmoSpace Space, EViewportTool Tool, float HandlePixels);

    /** How many centimeters of the world one pixel of the picture covers at Point */
    [[nodiscard]] static float GetWorldPerPixel(const FCameraView& Camera, FVector2 PictureSize, const FVector& Point);

    /** The shapes of Tool's gizmo on the picture, in pixels divided by Density; Hot is lit */
    [[nodiscard]] static TArray<FGizmoShape> BuildShapes(const FGizmoFrame& Frame, EViewportTool Tool,
        const FCameraView& Camera, FVector2 PictureSize, float Density, EGizmoPart Hot);

    /** The gizmo part whose shape is under Point or within Reach, middle first */
    [[nodiscard]] static EGizmoPart HitTest(TArrayView<const FGizmoShape> Shapes, FVector2 Point, float Reach);

    /** The line of sight through the picture point Pixel */
    [[nodiscard]] static FViewRay GetRay(const FCameraView& Camera, FVector2 PictureSize, FVector2 Pixel);

    /** How far along the line through Origin in direction Axis lies the point nearest the sight line */
    [[nodiscard]] static float GetAxisDistance(
        const FCameraView& Camera, FVector2 PictureSize, const FVector& Origin, const FVector& Axis, FVector2 Pixel);

    /** Where the line of sight through Pixel meets the plane facing Normal; unset when it misses */
    [[nodiscard]] static TOptional<FVector> GetPlanePoint(
        const FCameraView& Camera, FVector2 PictureSize, const FVector& Origin, const FVector& Normal, FVector2 Pixel);

    /** How far a drag from From to To turns around Axis through Origin, in radians */
    [[nodiscard]] static float GetRingAngle(const FCameraView& Camera, FVector2 PictureSize, const FVector& Origin,
        const FVector& Axis, FVector2 From, FVector2 To);

    /** Value rounded to the nearest multiple of Step; Value itself when Step is not above 0 */
    [[nodiscard]] static float Snap(float Value, float Step);

    /** Moves RawDegrees by whole turns to the nearest of PreviousDegrees */
    [[nodiscard]] static float Unwrap(float PreviousDegrees, float RawDegrees);

    /** The axis, 0 to 2, of an axis, plane or ring part; -1 for others */
    [[nodiscard]] static int32 GetAxisIndex(EGizmoPart Part);

    /** True for the parts that move along an axis, across a plane, around a ring, or at the middle */
    [[nodiscard]] static bool IsAxis(EGizmoPart Part) { return Part >= EGizmoPart::AxisX && Part <= EGizmoPart::AxisZ; }
    [[nodiscard]] static bool IsPlane(EGizmoPart Part) { return Part >= EGizmoPart::PlaneYZ && Part <= EGizmoPart::PlaneXY; }
    [[nodiscard]] static bool IsRing(EGizmoPart Part) { return Part >= EGizmoPart::RingX && Part <= EGizmoPart::RingZ; }

    /** The color of a handle along axis Index: X red, Y green, Z blue */
    [[nodiscard]] static FColor GetAxisColor(int32 Index);

    /** True when Point is inside the convex shape whose corners are Corners */
    [[nodiscard]] static bool IsInside(TArrayView<const FVector2> Corners, FVector2 Point);

private:
    /** Where Point shows on the picture, in its pixels divided by Density */
    [[nodiscard]] static bool ToCanvas(
        const FCameraView& Camera, FVector2 PictureSize, float Density, const FVector& Point, FVector2& OutPoint);

    /** Adds the ring around axis Index: the half that faces the eye, as lines */
    static void AddRing(TArray<FGizmoShape>& Shapes, const FGizmoFrame& Frame, int32 Index, const FCameraView& Camera,
        FVector2 PictureSize, float Density, FColor Color, float Width);

    /** Adds the square across the two axes other than Index, lit when Hot; none when seen edge-on */
    static void AddPlaneSquare(TArray<FGizmoShape>& Shapes, const FGizmoFrame& Frame, int32 Index,
        const FCameraView& Camera, FVector2 PictureSize, float Density, EGizmoPart Hot);

    /** Adds the handle along axis Index from Center, ending in Tool's arrow or box */
    static void AddAxisHandle(TArray<FGizmoShape>& Shapes, const FGizmoFrame& Frame, int32 Index, EViewportTool Tool,
        FVector2 Center, const FCameraView& Camera, FVector2 PictureSize, float Density, EGizmoPart Hot);

    /** Adds the convex shape Corners of Part, filled with Color and without an edge */
    static void AddArea(TArray<FGizmoShape>& Shapes, EGizmoPart Part, TArray<FVector2> Corners, FColor Color);

    /** The four corners of the square Half pixels either side of Center */
    [[nodiscard]] static TArray<FVector2> MakeSquare(FVector2 Center, float Half);

    /** The distance from Point to the segment from From to To */
    [[nodiscard]] static float GetSegmentDistance(FVector2 Point, FVector2 From, FVector2 To);

public: // Variables
    /** The length of a handle, in UI pixels */
    static constexpr float HandleLength = 72.0f;

    /** How near the mouse must be to a handle to take it, in UI pixels */
    static constexpr float HandleReach = 7.0f;
};
