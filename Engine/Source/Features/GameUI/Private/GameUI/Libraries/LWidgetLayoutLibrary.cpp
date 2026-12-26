#include "GameUI/Libraries/LWidgetLayoutLibrary.h"

#include "Core/Strings/Libraries/LTextFormatLibrary.h"

TArray<FWidgetRect> LWidgetLayoutLibrary::Arrange(const FWidgetTree& Tree, FVector2 Screen, float Scale, const FWidgetBindings& Bindings, const TFunction<FVector2(int32)>& MeasureText)
{
    // Laid out in the tree's own units, then scaled to the screen's pixels
    TArray<FWidgetRect> Rects;
    FWidgetRect Whole;
    Whole.Position = FVector2::Zero();
    Whole.Size = Screen / Scale;
    for (const FWidgetNode& Node : Tree.Nodes)
    {
        const FWidgetRect& Parent = Rects.IsValidIndex(Node.ParentIndex) ? Rects[Node.ParentIndex] : Whole;

        // A text or a button without a width, or a height, takes its text's
        FVector2 Size = Node.Size;
        if ((Node.Type == EWidgetType::Text || Node.Type == EWidgetType::Button) && (Size.X <= 0.0f || Size.Y <= 0.0f))
        {
            const FVector2 Measured = MeasureText ? MeasureText(Rects.Num()) : FVector2();
            Size = FVector2(Size.X > 0.0f ? Size.X : Measured.X, Size.Y > 0.0f ? Size.Y : Measured.Y);
        }

        // A widget that follows a point keeps to its anchor around it and hides while unbound
        const FVector2* const Point = Node.Follow.IsEmpty() ? nullptr : Bindings.Points.Find(Node.Follow);
        FWidgetRect AroundPoint;
        if (Point != nullptr)
        {
            AroundPoint.Position = *Point / Scale;
        }
        const FWidgetRect Box = Point != nullptr ? AroundPoint : Parent;
        FWidgetRect Rect = Place(Box, Node.Anchor, Node.Offset, Size);
        Rect.bShown = Parent.bShown && IsShown(Node, Bindings) && (Node.Follow.IsEmpty() || Point != nullptr);
        Rects.Add(Rect);
    }
    for (FWidgetRect& Rect : Rects)
    {
        Rect.Position *= Scale;
        Rect.Size *= Scale;
    }
    return Rects;
}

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

bool LWidgetLayoutLibrary::IsShown(const FWidgetNode& Node, const FWidgetBindings& Bindings)
{
    if (Node.Visible.IsEmpty())
    {
        return true;
    }
    const bool bNot = Node.Visible.StartsWith("!");
    const FString Name = bNot ? FString(Node.Visible.Mid(1)) : Node.Visible;
    const bool* const Flag = Bindings.Flags.Find(Name);
    const bool bOn = Flag != nullptr && *Flag;
    return bNot ? !bOn : bOn;
}

FString LWidgetLayoutLibrary::ResolveText(FStringView Text, FStringView Language, const FWidgetBindings& Bindings)
{
    return LTextFormatLibrary::Format(Text, Language, [&Bindings](FStringView Name)
    {
        const FString* const Bound = Bindings.Texts.Find(FString(Name));
        if (Bound == nullptr)
        {
            return TOptional<FTextValue>();
        }
        FTextValue Value;
        Value.Words = *Bound;
        return TOptional<FTextValue>(MoveTemp(Value));
    });
}

TArray<int32> LWidgetLayoutLibrary::GetShownButtons(const FWidgetTree& Tree, const TArray<FWidgetRect>& Rects)
{
    TArray<int32> Buttons;
    for (int32 Index = 0; Index < Tree.Nodes.Num(); ++Index)
    {
        if (Tree.Nodes[Index].Type == EWidgetType::Button && (!Rects.IsValidIndex(Index) || Rects[Index].bShown))
        {
            Buttons.Add(Index);
        }
    }
    return Buttons;
}

int32 LWidgetLayoutLibrary::MoveFocus(const FWidgetTree& Tree, const TArray<FWidgetRect>& Rects, int32 Focused, int32 Step)
{
    const TArray<int32> Buttons = GetShownButtons(Tree, Rects);
    if (Buttons.IsEmpty())
    {
        return -1;
    }
    const int32 Place = Buttons.Find(Focused);
    const int32 Next = Place == IndexNone ? 0 : ((Place + Step) % Buttons.Num() + Buttons.Num()) % Buttons.Num();
    return Buttons[Next];
}

int32 LWidgetLayoutLibrary::FindButton(const FWidgetTree& Tree, const TArray<FWidgetRect>& Rects, FVector2 Point)
{
    // Later widgets are drawn over the ones before
    for (int32 Index = LMathLibrary::Min(Tree.Nodes.Num(), Rects.Num()) - 1; Index >= 0; --Index)
    {
        if (Tree.Nodes[Index].Type == EWidgetType::Button && Rects[Index].bShown && Rects[Index].Contains(Point))
        {
            return Index;
        }
    }
    return -1;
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
