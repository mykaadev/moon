#pragma once

#include "CoreMinimal.h"
#include "UI/UITypes.h"

// A region for custom drawing, such as a graph, a timeline or a gizmo. It takes Size pixels
// at the cursor and reacts to the mouse as one widget. Coordinates are pixels from its
// top-left corner, and drawing is clipped to it
//
//     SUICanvas Canvas("FrameGraph", {SUI::GetAvailableSize().X, SUI::Scaled(80.0f)});
//     Canvas.FillRect({0.0f, 40.0f}, {6.0f, 80.0f}, SUI::GetStyle().Colors.Ok);
//     if (Canvas.WasClicked()) { SelectAt(Canvas.GetMousePosition()); }
class SUICanvas final
{
public: // Functions
    /** Constructor */
    SUICanvas(FStringView Id, FVector2 InSize);

    /** Ends drawing into the canvas */
    ~SUICanvas();

    SUICanvas(const SUICanvas&) = delete;
    SUICanvas& operator=(const SUICanvas&) = delete;

    /** The size of the canvas, in pixels */
    [[nodiscard]] FVector2 GetSize() const { return Size; }

    /** The top-left corner on the screen */
    [[nodiscard]] FVector2 GetOrigin() const { return Origin; }

    /** True while the mouse is over the canvas */
    [[nodiscard]] bool IsHovered() const { return bHovered; }

    /** True in the frame the canvas was clicked with the left button */
    [[nodiscard]] bool WasClicked() const { return bClicked; }

    /** True in the frame the canvas was double-clicked with the left button */
    [[nodiscard]] bool WasDoubleClicked() const { return bDoubleClicked; }

    /** True in the frame the right button is released on the canvas without dragging: a right-click that opens a menu */
    [[nodiscard]] bool WasRightClicked() const { return bRightClicked; }

    /** True in the frame any mouse button went down over the canvas */
    [[nodiscard]] bool WasPressed() const { return bPressed; }

    /** True while Button, pressed on the canvas, is held down, as when dragging */
    [[nodiscard]] bool IsDragging(EUIMouseButton Button) const;

    /** How far the mouse moved in this frame, in pixels */
    [[nodiscard]] FVector2 GetMouseDelta() const;

    /** The mouse wheel's turn in this frame while the mouse is over the canvas: positive away from the user */
    [[nodiscard]] float GetWheel() const;

    /** The mouse position, in pixels from the top-left corner of the canvas */
    [[nodiscard]] FVector2 GetMousePosition() const;

    /** Draws a texture from Min to Max, such as the picture of a viewport; TextureId as for SUI::Image */
    void Image(uint64 TextureId, FVector2 Min, FVector2 Max) const;

    /** Draws the part of a texture from UvMin to UvMax, each from 0 to 1, in the box from Min to Max, tinted */
    void ImagePart(uint64 TextureId, FVector2 Min, FVector2 Max, FVector2 UvMin, FVector2 UvMax, FColor Tint = FColor::White()) const;

    /** Draws Icon Height pixels high, centered on Center */
    void Icon(EUIIcon Icon, FVector2 Center, float Height, FColor Color) const;

    /** Fills a rectangle from Min to Max */
    void FillRect(FVector2 Min, FVector2 Max, FColor Color, float Rounding = 0.0f) const;

    /** Draws the outline of a rectangle from Min to Max */
    void StrokeRect(FVector2 Min, FVector2 Max, FColor Color, float Thickness = 1.0f, float Rounding = 0.0f) const;

    /** Draws a line */
    void Line(FVector2 From, FVector2 To, FColor Color, float Thickness = 1.0f) const;

    /** Draws a dashed line: Dash pixels drawn, then Gap pixels left out, from From to To */
    void DashedLine(FVector2 From, FVector2 To, FColor Color, float Dash, float Gap) const;

    /** Draws a line through Points, back to the first one when bClosed */
    void Polyline(TArrayView<const FVector2> Points, FColor Color, float Thickness = 1.0f, bool bClosed = false) const;

    /** Fills the convex shape whose corners are Points, in order */
    void FillConvex(TArrayView<const FVector2> Points, FColor Color) const;

    /** Fills a circle */
    void FillCircle(FVector2 Center, float Radius, FColor Color) const;

    /** Draws the outline of a circle */
    void StrokeCircle(FVector2 Center, float Radius, FColor Color, float Thickness = 1.0f) const;

    /** Draws text with its top-left corner at Position */
    void Text(FVector2 Position, FStringView Text, FColor Color) const;

    /** Draws text that wraps at Width pixels, with its top-left corner at Position, and returns its height */
    float TextWrapped(FVector2 Position, float Width, FStringView Text, FColor Color) const;

    /** Draws text inside the box from Min to Max, cut at its edges */
    void TextInBox(FVector2 Min, FVector2 Max, FStringView Text, FColor Color) const;

    /** A drag of the kind Type over the canvas: over it now, let go on it in this frame, and what it carries */
    [[nodiscard]] FUIDrop GetDrop(FStringView Type, bool bHideDragPicture = false) const;

    /** True when a drag that began on the canvas is starting or going on: then draw what follows the mouse, and call SUI::EndDragSource. Call it before any widget inside the canvas */
    [[nodiscard]] bool BeginDragSource(FStringView Type, FStringView Payload) const;

private: // Variables
    /** The canvas's widget id, for drops */
    uint32 WidgetId = 0;

    /** The top-left corner on the screen, in pixels */
    FVector2 Origin;

    /** The size, in pixels */
    FVector2 Size;

    /** True while the mouse is over the canvas */
    bool bHovered = false;

    /** True in the frame the canvas was clicked */
    bool bClicked = false;

    /** True while a mouse button pressed on the canvas is held */
    bool bActive = false;

    /** True in the frame the canvas was double-clicked */
    bool bDoubleClicked = false;

    /** True in the frame of a right-click on the canvas */
    bool bRightClicked = false;

    /** True when a mouse button went down over it this frame */
    bool bPressed = false;
};
