#pragma once

#include "CoreMinimal.h"
#include "UI/UITypes.h"

// Draws a game's screens over an area of the window, with fonts at any size, and reads the
// mouse over that area. Positions are in points from the area's top-left corner:
//
//     SUIPainter Painter(GamePosition, GameSize, EUIPainterLayer::BehindPanels);
//     Painter.Text(Font, 22.0f, {20.0f, 20.0f}, "SCORE 480", FColor::White());
//     if (Painter.WasClicked()) { Choose(Painter.GetMousePosition()); }
class SUIPainter final
{
public: // Functions
    /** A painter over the area at Origin of size Size, in window points, drawing on Layer */
    SUIPainter(FVector2 InOrigin, FVector2 InSize, EUIPainterLayer Layer);

    /** Ends the area's clipping */
    ~SUIPainter();

    SUIPainter(const SUIPainter&) = delete;
    SUIPainter& operator=(const SUIPainter&) = delete;

    /** The area's size, in points */
    [[nodiscard]] FVector2 GetSize() const { return Size; }

    /** True while the mouse is over the area and not over a panel in front of it */
    [[nodiscard]] bool IsHovered() const { return bHovered; }

    /** True on the frame the left button went down over the area */
    [[nodiscard]] bool WasClicked() const { return bClicked; }

    /** True when the mouse moved over the area this frame */
    [[nodiscard]] bool HasMouseMoved() const { return bMouseMoved; }

    /** The mouse, in points from the area's top-left corner */
    [[nodiscard]] FVector2 GetMousePosition() const;

    /** Fills the rectangle at Position of size RectSize */
    void FillRect(FVector2 Position, FVector2 RectSize, FColor Color) const;

    /** Draws the texture TextureId over the rectangle at Center of size ImageSize, turned by Angle radians counterclockwise */
    void Image(uint64 TextureId, FVector2 Center, FVector2 ImageSize, float Angle, FColor Tint) const;

    /** Draws Text in Font at FontSize points, with its top-left corner at Position */
    void Text(FUIFont Font, float FontSize, FVector2 Position, FStringView Text, FColor Color) const;

    /** The size Text covers in Font at FontSize points */
    [[nodiscard]] static FVector2 MeasureText(FUIFont Font, float FontSize, FStringView Text);

private: // Variables
    /** Where the shapes go */
    struct ImDrawList* DrawList = nullptr;

    /** The area's top-left corner in window points */
    FVector2 Origin;

    /** The area's size in window points */
    FVector2 Size;

    /** True while the mouse is over the area this frame */
    bool bHovered = false;

    /** True when the area was clicked this frame */
    bool bClicked = false;

    /** True when the mouse moved over the area this frame */
    bool bMouseMoved = false;
};
