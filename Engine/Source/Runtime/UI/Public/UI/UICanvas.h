#pragma once

#include "CoreMinimal.h"

// A region for custom drawing, such as a graph, a timeline or a gizmo. It takes Size pixels
// at the cursor and reacts to the mouse as one widget. Coordinates are pixels from its
// top-left corner, and drawing is clipped to it
//
//     FUICanvas Canvas("FrameGraph", {FUI::GetAvailableSize().X, FUI::Scaled(80.0f)});
//     Canvas.FillRect({0.0f, 40.0f}, {6.0f, 80.0f}, FUI::GetStyle().Colors.Ok);
//     if (Canvas.WasClicked()) { SelectAt(Canvas.GetMousePosition()); }
class FUICanvas final
{
public: // Functions
    /** Constructor */
    FUICanvas(FStringView Id, FVector2 InSize);

    /** Ends drawing into the canvas */
    ~FUICanvas();

    FUICanvas(const FUICanvas&) = delete;
    FUICanvas& operator=(const FUICanvas&) = delete;

    /** The size of the canvas, in pixels */
    [[nodiscard]] FVector2 GetSize() const { return Size; }

    /** True while the mouse is over the canvas */
    [[nodiscard]] bool IsHovered() const { return bHovered; }

    /** True in the frame the canvas was clicked with the left button */
    [[nodiscard]] bool WasClicked() const { return bClicked; }

    /** The mouse position, in pixels from the top-left corner of the canvas */
    [[nodiscard]] FVector2 GetMousePosition() const;

    /** Fills a rectangle from Min to Max */
    void FillRect(FVector2 Min, FVector2 Max, FColor Color, float Rounding = 0.0f) const;

    /** Draws the outline of a rectangle from Min to Max */
    void StrokeRect(FVector2 Min, FVector2 Max, FColor Color, float Thickness = 1.0f, float Rounding = 0.0f) const;

    /** Draws a line */
    void Line(FVector2 From, FVector2 To, FColor Color, float Thickness = 1.0f) const;

    /** Draws a dashed line: Dash pixels drawn, then Gap pixels left out, from From to To */
    void DashedLine(FVector2 From, FVector2 To, FColor Color, float Dash, float Gap) const;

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

private: // Variables
    /** The top-left corner on the screen, in pixels */
    FVector2 Origin;

    /** The size, in pixels */
    FVector2 Size;

    /** True while the mouse is over the canvas */
    bool bHovered = false;

    /** True in the frame the canvas was clicked */
    bool bClicked = false;
};
