#include "GameUI/Libraries/LWidgetLayoutLibrary.h"

FWidgetRect LWidgetLayoutLibrary::Place(const FWidgetRect& Parent, EWidgetAnchor Anchor, FVector2 Offset, FVector2 Size)
{
    if (Anchor == EWidgetAnchor::Fill)
    {
        FWidgetRect Filled;
        Filled.Position = Parent.Position + Offset;
        Filled.Size = FVector2(LMathLibrary::Max(0.0f, Parent.Size.X - Offset.X * 2.0f), LMathLibrary::Max(0.0f, Parent.Size.Y - Offset.Y * 2.0f));
        return Filled;
    }

    // 0 keeps to the start, 1 to the middle, 2 to the end, on each axis
    const int32 Column = static_cast<int32>(Anchor) % 3;
    const int32 Row = static_cast<int32>(Anchor) / 3;
    const auto Along = [](int32 Side, float Start, float Room, float Inward, float Length)
    {
        return Side == 0 ? Start + Inward : (Side == 1 ? Start + (Room - Length) * 0.5f + Inward : Start + Room - Inward - Length);
    };
    FWidgetRect Placed;
    Placed.Position = FVector2(Along(Column, Parent.Position.X, Parent.Size.X, Offset.X, Size.X),
        Along(Row, Parent.Position.Y, Parent.Size.Y, Offset.Y, Size.Y));
    Placed.Size = Size;
    return Placed;
}

FWidgetRect LWidgetLayoutLibrary::GetShared(const FWidgetRect& A, const FWidgetRect& B)
{
    const FVector2 Min(LMathLibrary::Max(A.Position.X, B.Position.X), LMathLibrary::Max(A.Position.Y, B.Position.Y));
    const FVector2 Max(LMathLibrary::Min(A.Position.X + A.Size.X, B.Position.X + B.Size.X), LMathLibrary::Min(A.Position.Y + A.Size.Y, B.Position.Y + B.Size.Y));
    FWidgetRect Shared;
    Shared.Position = Min;
    Shared.Size = FVector2(LMathLibrary::Max(Max.X - Min.X, 0.0f), LMathLibrary::Max(Max.Y - Min.Y, 0.0f));
    return Shared;
}

const FWidgetStyle& LWidgetLayoutLibrary::FindStyle(const FWidgetStyleSet& Styles, FStringView Name)
{
    static const FWidgetStyle Plain;
    for (const FWidgetStyle& Style : Styles.Styles)
    {
        if (Style.Name == Name)
        {
            return Style;
        }
    }
    return Plain;
}

float LWidgetLayoutLibrary::GetAlignOffset(EWidgetAlign Align, float Room)
{
    switch (Align)
    {
    case EWidgetAlign::Left:   return 0.0f;
    case EWidgetAlign::Center: return Room * 0.5f;
    case EWidgetAlign::Right:  return Room;
    }
    return 0.0f;
}
