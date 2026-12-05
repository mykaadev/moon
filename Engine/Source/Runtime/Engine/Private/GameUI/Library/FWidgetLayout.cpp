#include "GameUI/Library/FWidgetLayout.h"

TArray<FWidgetRect> FWidgetLayout::Arrange(const FWidgetTree& Tree, FVector2 Screen, const FWidgetBindings& Bindings, const TFunction<FVector2(const FWidgetNode&, FStringView)>& MeasureText)
{
    TArray<FWidgetRect> Rects;
    const FWidgetRect Whole{.Position = FVector2::Zero(), .Size = Screen};
    for (const FWidgetNode& Node : Tree.Nodes)
    {
        const FWidgetRect& Parent = Node.Parent >= 0 && Node.Parent < Rects.Num() ? Rects[Node.Parent] : Whole;

        // A text or a button without a width, or a height, takes its text's
        FVector2 Size = Node.Size;
        if ((Node.Kind == EWidgetKind::Text || Node.Kind == EWidgetKind::Button) && (Size.X <= 0.0f || Size.Y <= 0.0f))
        {
            const FVector2 Measured = MeasureText ? MeasureText(Node, ResolveText(Node.Text, Bindings)) : FVector2{};
            Size = {Size.X > 0.0f ? Size.X : Measured.X, Size.Y > 0.0f ? Size.Y : Measured.Y};
        }

        // A widget that follows a point keeps to its anchor around it, as in a box of no size there
        if (!Node.Follow.IsEmpty())
        {
            const FVector2* const Point = Bindings.Points.Find(Node.Follow);
            const FVector2 At = Point != nullptr ? FVector2{Point->X * Screen.X, Point->Y * Screen.Y} : FVector2{};
            FWidgetRect Rect = Place({.Position = At, .Size = FVector2{}}, Node.Anchor, Node.Offset, Size);
            Rect.bShown = Point != nullptr && Parent.bShown && IsShown(Node, Bindings);
            Rects.Add(Rect);
            continue;
        }
        FWidgetRect Rect = Place(Parent, Node.Anchor, Node.Offset, Size);
        Rect.bShown = Parent.bShown && IsShown(Node, Bindings);
        Rects.Add(Rect);
    }
    return Rects;
}

FWidgetRect FWidgetLayout::Place(const FWidgetRect& Parent, EWidgetAnchor Anchor, FVector2 Offset, FVector2 Size)
{
    if (Anchor == EWidgetAnchor::Fill)
    {
        return {.Position = Parent.Position + Offset, .Size = {FMath::Max(0.0f, Parent.Size.X - Offset.X * 2.0f), FMath::Max(0.0f, Parent.Size.Y - Offset.Y * 2.0f)}};
    }

    // 0 keeps to the start, 1 to the middle, 2 to the end, on each axis
    const int32 Column = static_cast<int32>(Anchor) % 3;
    const int32 Row = static_cast<int32>(Anchor) / 3;
    const auto Along = [](int32 Side, float Start, float Room, float Inward, float Length)
    {
        return Side == 0 ? Start + Inward : (Side == 1 ? Start + (Room - Length) * 0.5f + Inward : Start + Room - Inward - Length);
    };
    return {
        .Position = {Along(Column, Parent.Position.X, Parent.Size.X, Offset.X, Size.X), Along(Row, Parent.Position.Y, Parent.Size.Y, Offset.Y, Size.Y)},
        .Size = Size,
    };
}

bool FWidgetLayout::IsShown(const FWidgetNode& Node, const FWidgetBindings& Bindings)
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

FString FWidgetLayout::ResolveText(FStringView Text, const FWidgetBindings& Bindings)
{
    FString Out;
    int32 Index = 0;
    while (Index < Text.Len())
    {
        const int32 Open = Text.Find("{", ECaseSensitivity::Sensitive, Index);
        const int32 Close = Open >= 0 ? Text.Find("}", ECaseSensitivity::Sensitive, Open + 1) : -1;
        if (Open < 0 || Close < 0)
        {
            Out.Append(Text.Mid(Index));
            break;
        }
        Out.Append(Text.Mid(Index, Open - Index));
        const FString Name(Text.Mid(Open + 1, Close - Open - 1));
        const FString* const Bound = Bindings.Texts.Find(Name);
        Out.Append(Bound != nullptr ? FStringView(*Bound) : Text.Mid(Open, Close - Open + 1));
        Index = Close + 1;
    }
    return Out;
}
