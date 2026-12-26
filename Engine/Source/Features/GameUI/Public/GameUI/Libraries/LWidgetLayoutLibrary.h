#pragma once

#include "Core/CoreMinimal.h"
#include "GameUI/Types/FWidgetStyleSet.h"
#include "GameUI/Types/FWidgetTree.h"
#include "GameUI/Types/GameUITypes.h"

// Lays a widget tree out on a screen by each widget's anchor and offset
class LWidgetLayoutLibrary final
{
public: // Functions
    LWidgetLayoutLibrary() = delete;

    /** Where each widget of Tree goes on a Screen of pixels, in the tree's order; MeasureText gives the size of the words of the widget at an index */
    [[nodiscard]] static TArray<FWidgetRect> Arrange(const FWidgetTree& Tree, FVector2 Screen, float Scale, const FWidgetBindings& Bindings, const TFunction<FVector2(int32)>& MeasureText);

    /** Where a box of Size goes in Parent, kept to Anchor with Offset inward */
    [[nodiscard]] static FWidgetRect Place(const FWidgetRect& Parent, EWidgetAnchor Anchor, FVector2 Offset, FVector2 Size);

    /** True when the widget's Visible flag lets it show */
    [[nodiscard]] static bool IsShown(const FWidgetNode& Node, const FWidgetBindings& Bindings);

    /** Text with each {Name} replaced by the text bound to Name, and each choice made by the rules of Language; an unbound name stays as it is */
    [[nodiscard]] static FString ResolveText(FStringView Text, FStringView Language, const FWidgetBindings& Bindings);

    /** The shown buttons of Tree, by their place in it, in the tree's order */
    [[nodiscard]] static TArray<int32> GetShownButtons(const FWidgetTree& Tree, const TArray<FWidgetRect>& Rects);

    /** The place in Tree of the shown button Step on from Focused, around the ends; the first one when Focused does not show, or -1 for none */
    [[nodiscard]] static int32 MoveFocus(const FWidgetTree& Tree, const TArray<FWidgetRect>& Rects, int32 Focused, int32 Step);

    /** The place in Tree of the topmost shown button at Point, or -1 */
    [[nodiscard]] static int32 FindButton(const FWidgetTree& Tree, const TArray<FWidgetRect>& Rects, FVector2 Point);

    /** The style named Name in Styles, or a plain one when there is none */
    [[nodiscard]] static const FWidgetStyle& FindStyle(const FWidgetStyleSet& Styles, FStringView Name);

    /** How far right a text goes in a box with Room to spare, for Align */
    [[nodiscard]] static float GetAlignOffset(EWidgetAlign Align, float Room);
};
