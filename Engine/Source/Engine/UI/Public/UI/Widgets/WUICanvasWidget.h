#pragma once

#include "Core/CoreMinimal.h"
#include "UI/Types/FUIBarPart.h"
#include "UI/Types/FUIDrop.h"
#include "UI/Types/FUIFont.h"
#include "UI/Types/FUISite.h"
#include "UI/Types/UITypes.h"

// Custom drawing and mouse input over a box, in points from its top-left
class WUICanvasWidget final
{
public: // Functions
    /** A canvas of InSize points at the cursor, reacting to the mouse as one widget named Id. With bHoldsWidgets, widgets drawn
     * over it with MUIPlacedScope take the mouse from it */
    WUICanvasWidget(FStringView Id, FVector2 InSize, bool bHoldsWidgets = false);

    /** A canvas over the window area at InOrigin of size InSize in points, on Layer */
    WUICanvasWidget(FVector2 InOrigin, FVector2 InSize, EUICanvasLayer Layer);

    /** Ends drawing into the canvas */
    ~WUICanvasWidget();

    WUICanvasWidget(const WUICanvasWidget&) = delete;
    WUICanvasWidget& operator=(const WUICanvasWidget&) = delete;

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

    /** True in the frame the right button is released on the canvas without dragging */
    [[nodiscard]] bool WasRightClicked() const { return bRightClicked; }

    /** True in the frame the canvas was clicked with the middle button, as to close a tab */
    [[nodiscard]] bool WasMiddleClicked() const { return bMiddleClicked; }

    /** True in the frame any mouse button went down over the canvas */
    [[nodiscard]] bool WasPressed() const { return bPressed; }

    /** True while Button, pressed on the canvas, is held down; false without an id */
    [[nodiscard]] bool IsDragging(EUIMouseButton Button) const;

    /** How far the mouse moved in this frame, in points */
    [[nodiscard]] FVector2 GetMouseDelta() const;

    /** The mouse wheel's turn in this frame while the mouse is over the canvas */
    [[nodiscard]] float GetWheel() const;

    /** The mouse position, in points from the top-left corner of the canvas */
    [[nodiscard]] FVector2 GetMousePosition() const;

    /** Shares the mouse and the fingers over the canvas, and the keys while a button holds it, with the game; call it every frame */
    void ShareInput() const;

    /** Cuts what is drawn from now on at the edges of the box from Min to Max, until EndClip */
    void BeginClip(FVector2 Min, FVector2 Max) const;

    /** Ends the last BeginClip */
    void EndClip() const;

    /** Draws a texture from Min to Max, tinted and turned by Angle radians; nothing for the texture 0 */
    void Image(uint64 TextureId, FVector2 Min, FVector2 Max, FColor Tint = FColor::White(), float Angle = 0.0f) const;

    /** Draws the part of a texture from UvMin to UvMax in the box from Min to Max, tinted; nothing for the texture 0 */
    void ImagePart(uint64 TextureId, FVector2 Min, FVector2 Max, FVector2 UvMin, FVector2 UvMax,
        FColor Tint = FColor::White()) const;

    /** Draws a texture over the box with Corners, each of which shows the part of the texture at its place in Uvs; in order around the box. For
     * parts that are mirrored or turned. Nothing for the texture 0 */
    void ImageCorners(uint64 TextureId, const FVector2 (&Corners)[4], const FVector2 (&Uvs)[4], FColor Tint = FColor::White()) const;

    /** While bSharp, textures keep sharp pixels when drawn larger; end with false */
    void SetSharpPixels(bool bSharp) const;

    /** Draws Icon Height points high, centered on Center */
    void Icon(FUIIcon Icon, FVector2 Center, float Height, FColor Color) const;

    /** Fills a rectangle from Min to Max */
    void FillRect(FVector2 Min, FVector2 Max, FColor Color, float Rounding = 0.0f) const;

    /** Draws the outline of a rectangle from Min to Max */
    void StrokeRect(FVector2 Min, FVector2 Max, FColor Color, float Thickness = 1.0f, float Rounding = 0.0f) const;

    /** Draws a bar from Min to Max that shows Parts beside each other, each at least so wide that people see it, on the color
        of what Parts leave of Whole. The part under the mouse, Parts.Num() for what they leave, or IndexNone */
    int32 PartBar(FVector2 Min, FVector2 Max, TArrayView<const FUIBarPart> Parts, float Whole) const;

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

    /** The letters of Text that Font has no picture for, each once */
    [[nodiscard]] static FString FindMissingLetters(FUIFont Font, FStringView Text);

    /** The height of Text that wraps at Width points, in the font in use */
    [[nodiscard]] static float MeasureWrapped(FStringView Text, float Width);

    /** Draws text that wraps at Width points from Position, and returns its height */
    float TextWrapped(FVector2 Position, float Width, FStringView Text, FColor Color) const;

    /** Draws text inside the box from Min to Max, cut at its edges */
    void TextInBox(FVector2 Min, FVector2 Max, FStringView Text, FColor Color) const;

    /** Draws text wrapped at Width in at most MaxLines, ending in an ellipsis if cut */
    float TextLines(FVector2 Position, float Width, int32 MaxLines, FStringView Text, FColor Color) const;

    /** Tells the UI inspector about the part of the canvas from Min to Max that acts as a widget, such as a box of a graph */
    void Record(FStringView Type, FStringView Id, FVector2 Min, FVector2 Max, FStringView Tokens, bool bPartHovered, FUISite Site = FUISite::Here()) const;

    /** A drag of the type Type over the canvas: over it, dropped on it, and what it carries */
    [[nodiscard]] FUIDrop GetDrop(FStringView Type, bool bHideDragPicture = false) const;

    /** True when a drag that began on the canvas starts or continues */
    [[nodiscard]] bool BeginDragSource(FStringView Type, FStringView Payload) const;

private: // Functions
    /** Reads the clicks, the press and the move of the mouse once bHovered is known */
    void ReadMouse();

    /** Gives ImGui the points of a shape, which its next stroke or fill draws */
    void AddPath(TArrayView<const FVector2> Points) const;

private: // Variables
    /** Where the shapes go */
    struct ImDrawList* DrawList = nullptr;

    /** Whether textures keep sharp pixels now. ImGui starts a new draw for each change, so only real ones are told */
    mutable bool bSharpPixels = false;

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
