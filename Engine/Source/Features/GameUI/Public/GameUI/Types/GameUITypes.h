#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "Core/Math/Types/FColor.h"

// Where a widget sits in its parent: the corner, edge or middle it keeps to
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

// What a name that a widget gives stands for
enum class EWidgetBinding : uint8
{
    Text,
    Number,
    Flag,
    Color,
    Point,
    Image,
    List,
};

// A name that widgets give, and what it stands for
struct FWidgetBindingName final
{
    /** Names nothing yet */
    FWidgetBindingName() = default;

    /** InName, which stands for InType */
    FWidgetBindingName(FStringView InName, EWidgetBinding InType)
        : Name(InName)
        , Type(InType)
    {
    }

    /** The name, such as Score or Health.Current */
    FString Name;

    /** What it stands for */
    EWidgetBinding Type = EWidgetBinding::Text;
};

// Where a widget was laid out on the screen
struct FWidgetRect final
{
    /** Its top left corner, in pixels */
    FVector2 Position;

    /** Its size, in pixels */
    FVector2 Size;

    /** True when it and every widget it sits in are shown */
    bool bShown = true;

    /** True when it and Other share a part */
    [[nodiscard]] bool Overlaps(const FWidgetRect& Other) const
    {
        return Position.X < Other.Position.X + Other.Size.X && Other.Position.X < Position.X + Size.X && Position.Y < Other.Position.Y + Other.Size.Y
            && Other.Position.Y < Position.Y + Size.Y;
    }

    /** True when Point is inside it */
    [[nodiscard]] bool Contains(FVector2 Point) const { return Point.X >= Position.X && Point.Y >= Position.Y && Point.X < Position.X + Size.X && Point.Y < Position.Y + Size.Y; }
};

// What the game tells its widgets each frame, by name. Each item of a list has values of its own in the same way
struct FWidgetBindings final
{
    /** Forgets every value */
    void Clear() { *this = FWidgetBindings(); }

    /** Texts, such as Score = "480" */
    TMap<FString, FString> Texts;

    /** Texts that follow the language of the player, such as Hint = MTEXT("Hud.Jump", "Press {Key} to jump"); they count before Texts */
    TMap<FString, FText> LocalizedTexts;

    /** Numbers, such as Oxygen = 0.4 */
    TMap<FString, float> Numbers;

    /** Flags, such as LowOxygen = true */
    TMap<FString, bool> Flags;

    /** Colors, such as TimeColor */
    TMap<FString, FColor> Colors;

    /** Places on the screen, in pixels from its top left, such as Bay = (640, 290) */
    TMap<FString, FVector2> Points;

    /** Pictures, such as Icon */
    TMap<FString, FAssetId> Images;

    /** Lists, such as Items, with the values of each item. A widget in an item reads those before the ones of the whole screen */
    TMap<FString, TArray<FWidgetBindings>> Lists;
};
