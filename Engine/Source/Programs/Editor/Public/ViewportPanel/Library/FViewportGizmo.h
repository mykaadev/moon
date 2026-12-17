#pragma once

#include "CoreMinimal.h"
#include "Rendering/FCameraView.h"
#include "ViewportPanel/ViewportPanelTypes.h"

// The math of the viewport's move, rotate and scale gizmos, over a camera's view: where the
// handles are on the picture, which handle a point of the picture takes, and how far a drag
// moves, turns or scales along a handle. Positions on the picture are in its pixels
//
//     const FGizmoFrame Frame = FViewportGizmo::MakeFrame(Camera, PictureSize, Transform.World, EGizmoSpace::World,
// EViewportTool::Move, 72.0f);
//     const float Moved = FViewportGizmo::GetAxisDistance(Camera, PictureSize, Frame.Origin, Frame.Axes[0], Mouse) - AtStart;
class FViewportGizmo final
{
public: // Functions
    FViewportGizmo() = delete;

    /**
     * The gizmo on an entity at World: at its place, its handles along the world's axes or, in Local space, its own;
     * scale handles always follow its own axes. A handle shows HandlePixels long
     */
    [[nodiscard]] static FGizmoFrame MakeFrame(const FCameraView& Camera, FVector2 PictureSize, const FTransform& World,
        EGizmoSpace Space, EViewportTool Tool, float HandlePixels);

    /** How many centimeters of the world one pixel of the picture covers at Point */
    [[nodiscard]] static float GetWorldPerPixel(const FCameraView& Camera, FVector2 PictureSize, const FVector& Point);

    /**
     * The shapes of Tool's gizmo on the picture, in its pixels divided by Density: arrows or boxes along the axes,
     * squares between them, rings around them, and the middle. Hot is lit
     */
    [[nodiscard]] static TArray<FGizmoShape> BuildShapes(const FGizmoFrame& Frame, EViewportTool Tool,
        const FCameraView& Camera, FVector2 PictureSize, float Density, EGizmoPart Hot);

    /** The part whose shape is under Point, or within Reach of it; the middle first, then the nearest. None when nothing is that near */
    [[nodiscard]] static EGizmoPart HitTest(TArrayView<const FGizmoShape> Shapes, FVector2 Point, float Reach);

    /**
     * The line of sight through the picture point Pixel. An orthographic one starts far behind the picture, so it meets
     * what lies on either side of the view's plane
     */
    [[nodiscard]] static FViewRay GetRay(const FCameraView& Camera, FVector2 PictureSize, FVector2 Pixel);

    /**
     * How far along the line through Origin in the direction Axis lies the point nearest the line of sight through
     * Pixel, in centimeters
     */
    [[nodiscard]] static float GetAxisDistance(
        const FCameraView& Camera, FVector2 PictureSize, const FVector& Origin, const FVector& Axis, FVector2 Pixel);

    /**
     * Where the line of sight through Pixel meets the plane through Origin that faces Normal; unset when it runs along
     * the plane or meets it behind the eye
     */
    [[nodiscard]] static TOptional<FVector> GetPlanePoint(
        const FCameraView& Camera, FVector2 PictureSize, const FVector& Origin, const FVector& Normal, FVector2 Pixel);

    /**
     * How far a drag from the picture point From to To turns around Axis through Origin, in radians. Positive follows
     * the right-hand rule: a turn about +Z takes +X toward +Y
     */
    [[nodiscard]] static float GetRingAngle(const FCameraView& Camera, FVector2 PictureSize, const FVector& Origin,
        const FVector& Axis, FVector2 From, FVector2 To);

    /** Value rounded to the nearest multiple of Step; Value itself when Step is not above 0 */
    [[nodiscard]] static float Snap(float Value, float Step);

    /**
     * RawDegrees, an angle from -180 to 180, moved by whole turns to the nearest of PreviousDegrees, so an angle
     * followed frame by frame keeps counting past half a turn
     */
    [[nodiscard]] static float Unwrap(float PreviousDegrees, float RawDegrees);

    /** The axis, 0 to 2, of an axis, plane or ring part, where a plane's axis is the one across it; -1 for the others */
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
    /** Where Point shows on the picture, in its pixels divided by Density; false when it is behind the eye */
    [[nodiscard]] static bool ToCanvas(
        const FCameraView& Camera, FVector2 PictureSize, float Density, const FVector& Point, FVector2& OutPoint);

    /** Adds the ring around axis Index: the half that faces the eye, as lines */
    static void AddRing(TArray<FGizmoShape>& Shapes, const FGizmoFrame& Frame, int32 Index, const FCameraView& Camera,
        FVector2 PictureSize, float Density, FColor Color, float Width);

    /** Adds the square across the two axes other than Index, filled and outlined, lit when it is Hot; none when it is seen edge-on */
    static void AddPlaneSquare(TArray<FGizmoShape>& Shapes, const FGizmoFrame& Frame, int32 Index,
        const FCameraView& Camera, FVector2 PictureSize, float Density, EGizmoPart Hot);

    /** Adds the handle along axis Index from Center, ending in Tool's arrow or box, lit when it is Hot; none when it points at the eye */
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

    /** A snapped move's step, in centimeters */
    static constexpr float SnapLocation = 16.0f;

    /** A snapped turn's step, in degrees */
    static constexpr float SnapRotationDegrees = 15.0f;

    /** A snapped scale's step */
    static constexpr float SnapScale = 0.25f;
};
