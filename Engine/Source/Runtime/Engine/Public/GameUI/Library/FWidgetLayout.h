#pragma once

#include "CoreMinimal.h"
#include "GameUI/Data/FWidgetTree.h"
#include "GameUI/GameUITypes.h"

// Lays a widget tree out on a screen: each widget keeps to its anchor in its parent, its offset
// measured inward, and a text without a width takes its text's. A widget that follows a point
// keeps to its anchor around that point instead, and hides while the point is not bound. It
// also reads the bindings that a widget names
class FWidgetLayout final
{
public: // Functions
    FWidgetLayout() = delete;

    /** Where each widget of Tree goes on a Screen of pixels, in the tree's order, with Scale pixels to each unit of the tree; MeasureText gives a text's size in units */
    [[nodiscard]] static TArray<FWidgetRect> Arrange(const FWidgetTree& Tree, FVector2 Screen, float Scale, const FWidgetBindings& Bindings, const TFunction<FVector2(const FWidgetNode&, FStringView)>& MeasureText);

    /** Where a box of Size goes in Parent, kept to Anchor with Offset inward */
    [[nodiscard]] static FWidgetRect Place(const FWidgetRect& Parent, EWidgetAnchor Anchor, FVector2 Offset, FVector2 Size);

    /** True when the widget's Visible flag lets it show */
    [[nodiscard]] static bool IsShown(const FWidgetNode& Node, const FWidgetBindings& Bindings);

    /** Text with each {Name} replaced by the text bound to Name; an unbound name stays as it is */
    [[nodiscard]] static FString ResolveText(FStringView Text, const FWidgetBindings& Bindings);
};
