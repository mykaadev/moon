#pragma once

#include "CoreMinimal.h"
#include "Math/FColor.h"

// What a widget is
enum class EWidgetType : uint8
{
    Panel,  // A box of its style's background, which holds other widgets
    Text,   // A line of text
    Bar,    // A box filled from the left by a value from 0 to 1, such as oxygen
    Image,  // A texture
    Button, // A text that takes focus in a menu, and is chosen with Confirm
};

// Where a widget sits in its parent: the corner, edge or middle it keeps to as the screen
// changes size. Offset measures inward from there. Fill stretches it over the parent, less
// Offset on every side
enum class EWidgetAnchor : uint8
{
    TopLeft,
    Top,
    TopRight,
    Left,
    Center,
    Right,
    BottomLeft,
    Bottom,
    BottomRight,
    Fill,
};

// Where a widget's text sits across its box
enum class EWidgetAlign : uint8
{
    Left,
    Center,
    Right,
};

// Where a widget was laid out on the screen
struct FWidgetRect final
{
    /** Its top left corner, in pixels */
    FVector2 Position{};

    /** Its size, in pixels */
    FVector2 Size{};

    /** True when it and every widget it sits in are shown */
    bool bShown = true;

    /** True when Point is inside it */
    [[nodiscard]] bool Contains(FVector2 Point) const { return Point.X >= Position.X && Point.Y >= Position.Y && Point.X < Position.X + Size.X && Point.Y < Position.Y + Size.Y; }
};

// What the game tells its widgets each frame, by name: texts for {Name} in a widget's text,
// numbers for bars, flags for Visible, colors for Color, and points for Follow
struct FWidgetBindings final
{
    /** Texts, such as Score = "480" */
    TMap<FString, FString> Texts;

    /** Numbers, such as Oxygen = 0.4 */
    TMap<FString, float> Numbers;

    /** Flags, such as LowOxygen = true */
    TMap<FString, bool> Flags;

    /** Colors, such as TimeColor */
    TMap<FString, FColor> Colors;

    /** Places on the screen, in pixels from its top left, such as Bay = (640, 290) */
    TMap<FString, FVector2> Points;
};
