#pragma once

#include "CoreMinimal.h"
#include "UI/Data/FUIDrop.h"
#include "UI/Data/FUIFont.h"
#include "UI/UITypes.h"

// Custom drawing over a box, such as a graph, a gizmo or a game's screens, and the mouse over it.
// Positions are points from the box's top-left corner (a point is a pixel at a pixel density of 1),
// boxes are given by their Min and Max corners, and drawing is clipped to it. Given an id, it takes
// Size points at the cursor as one widget; given a place, it covers that area of the window without
// taking room:
//
//     SUICanvas Canvas("FrameGraph", FVector2(SUI::GetAvailableSize().X, SUI::Scaled(80.0f)));
//     Canvas.FillRect(FVector2(0.0f, 40.0f), FVector2(6.0f, 80.0f), SUI::GetStyle().Colors.Ok);
//     if (Canvas.WasClicked()) { SelectAt(Canvas.GetMousePosition()); }
//
//     SUICanvas Hud(GamePosition, GameSize, EUICanvasLayer::BehindPanels);
//     Hud.Text(Font, 22.0f, FVector2(20.0f, 20.0f), "SCORE 480", FColor::White());
class SUICanvas final
{
public: // Functions
    /** A canvas of InSize points at the cursor, reacting to the mouse as one widget named Id */
    SUICanvas(FStringView Id, FVector2 InSize);

    /** A canvas over the window area at InOrigin of size InSize, in points, drawing on Layer; it takes no room, and
     *  cannot be dragged or dropped on */
    SUICanvas(FVector2 InOrigin, FVector2 InSize, EUICanvasLayer Layer);

    /** Ends drawing into the canvas */
    ~SUICanvas();

    SUICanvas(const SUICanvas&) = delete;
    SUICanvas& operator=(const SUICanvas&) = delete;

    /** The size of the canvas, in points */
    [[nodiscard]] FVector2 GetSize() const { return Size; }

    /** The top-left corner on the screen, in points */
    [[nodiscard]] FVector2 GetOrigin() const { return Origin; }

    /** True when it draws behind every panel */
    [[nodiscard]] bool IsBehindPanels() const { return bBehindPanels; }

    /** True while the mouse is over the canvas and not over a panel in front of it */
    [[nodiscard]] bool IsHovered() const { return bHovered; }

    /** False while the canvas is scrolled out of view, so what it shows need not be made */
    [[nodiscard]] bool IsVisible() const { return bVisible; }

    /** True when the mouse moved over the canvas in this frame */
    [[nodiscard]] bool HasMouseMoved() const { return bMouseMoved; }

    /** True in the frame the canvas was clicked with the left button */
    [[nodiscard]] bool WasClicked() const { return bClicked; }

    /** True in the frame the canvas was double-clicked with the left button */
    [[nodiscard]] bool WasDoubleClicked() const { return bDoubleClicked; }

    /** True in the frame the right button is released on the canvas without dragging: a right-click that opens a
     *  menu */
    [[nodiscard]] bool WasRightClicked() const { return bRightClicked; }

    /** True in the frame the canvas was clicked with the middle button, as to close a tab */
    [[nodiscard]] bool WasMiddleClicked() const { return bMiddleClicked; }

    /** True in the frame any mouse button went down over the canvas */
    [[nodiscard]] bool WasPressed() const { return bPressed; }

    /** True while Button, pressed on the canvas, is held down, as when dragging; always false without an id */
    [[nodiscard]] bool IsDragging(EUIMouseButton Button) const;

    /** How far the mouse moved in this frame, in points */
    [[nodiscard]] FVector2 GetMouseDelta() const;

    /** The mouse wheel's turn in this frame while the mouse is over the canvas: positive away from the user */
    [[nodiscard]] float GetWheel() const;

    /** The mouse position, in points from the top-left corner of the canvas */
    [[nodiscard]] FVector2 GetMousePosition() const;

    /** Draws a texture from Min to Max, such as the picture of a viewport, tinted and turned by Angle radians
     *  counterclockwise about its center; TextureId as for SUI::Image */
    void Image(uint64 TextureId, FVector2 Min, FVector2 Max, FColor Tint = FColor::White(), float Angle = 0.0f) const;

    /** Draws the part of a texture from UvMin to UvMax, each from 0 to 1, in the box from Min to Max, tinted */
    void ImagePart(uint64 TextureId, FVector2 Min, FVector2 Max, FVector2 UvMin, FVector2 UvMax,
        FColor Tint = FColor::White()) const;

    /** While bSharp, the textures drawn keep their pixels as sharp squares where they draw larger, as pixel art does;
     *  end it with false, since the panel keeps it */
    void SetSharpPixels(bool bSharp) const;

    /** Draws Icon Height points high, centered on Center */
    void Icon(EUIIcon Icon, FVector2 Center, float Height, FColor Color) const;

    /** Fills a rectangle from Min to Max */
    void FillRect(FVector2 Min, FVector2 Max, FColor Color, float Rounding = 0.0f) const;

    /** Draws the outline of a rectangle from Min to Max */
    void StrokeRect(FVector2 Min, FVector2 Max, FColor Color, float Thickness = 1.0f, float Rounding = 0.0f) const;

    /** Draws a line */
    void Line(FVector2 From, FVector2 To, FColor Color, float Thickness = 1.0f) const;

    /** Draws a dashed line: Dash points drawn, then Gap points left out, from From to To */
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

    /** Draws Text in Font at FontSize points, with its top-left corner at Position */
    void Text(FUIFont Font, float FontSize, FVector2 Position, FStringView Text, FColor Color) const;

    /** The size Text covers in Font at FontSize points */
    [[nodiscard]] static FVector2 MeasureText(FUIFont Font, float FontSize, FStringView Text);

    /** Draws text that wraps at Width points, with its top-left corner at Position, and returns its height */
    float TextWrapped(FVector2 Position, float Width, FStringView Text, FColor Color) const;

    /** Draws text inside the box from Min to Max, cut at its edges */
    void TextInBox(FVector2 Min, FVector2 Max, FStringView Text, FColor Color) const;

    /** Draws text from Position wrapped at Width, in at most MaxLines lines; the last line ends in an ellipsis when
     *  the text needs more. Returns the height of the lines drawn */
    float TextLines(FVector2 Position, float Width, int32 MaxLines, FStringView Text, FColor Color) const;

    /** A drag of the type Type over the canvas: over it now, let go on it in this frame, and what it carries */
    [[nodiscard]] FUIDrop GetDrop(FStringView Type, bool bHideDragPicture = false) const;

    /** True when a drag that began on the canvas is starting or going on: then draw what follows the mouse, and call
     *  SUI::EndDragSource. Call it before any widget inside the canvas; always false without an id */
    [[nodiscard]] bool BeginDragSource(FStringView Type, FStringView Payload) const;

private: // Functions
    /** Reads the clicks, the press and the move of the mouse once bHovered is known */
    void ReadMouse();

private: // Variables
    /** Where the shapes go */
    struct ImDrawList* DrawList = nullptr;

    /** The canvas's widget id, for drops; 0 for a canvas over an area */
    uint32 WidgetId = 0;

    /** The top-left corner on the screen, in points */
    FVector2 Origin;

    /** The size, in points */
    FVector2 Size;

    /** True while the mouse is over the canvas */
    bool bHovered = false;

    /** True while a part of the canvas can be seen */
    bool bVisible = true;

    /** True in the frame the canvas was clicked */
    bool bClicked = false;

    /** True while a mouse button pressed on the canvas is held */
    bool bActive = false;

    /** True in the frame the canvas was double-clicked */
    bool bDoubleClicked = false;

    /** True in the frame of a right-click on the canvas */
    bool bRightClicked = false;

    /** True in the frame the canvas was clicked with the middle button */
    bool bMiddleClicked = false;

    /** True when a mouse button went down over it this frame */
    bool bPressed = false;

    /** True when the mouse moved over it this frame */
    bool bMouseMoved = false;

    /** True when it draws under every panel, clipped on its own draw list */
    bool bBehindPanels = false;
};
