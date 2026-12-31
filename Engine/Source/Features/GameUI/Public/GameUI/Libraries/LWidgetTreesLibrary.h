#pragma once

#include "Core/CoreMinimal.h"
#include "GameUI/Types/FWidgetTree.h"

// Changes the widgets of a tree and keeps each parent before its children
class LWidgetTreesLibrary final
{
public: // Functions
    LWidgetTreesLibrary() = delete;

    /** The category of the words of Tree in the language files: its own, or the name of its file at Path */
    [[nodiscard]] static FString GetCategory(const FWidgetTree& Tree, FStringView Path);

    /** How many widgets the widget at Index sits in */
    [[nodiscard]] static int32 GetDepth(const FWidgetTree& Tree, int32 Index);

    /** True when the widget at Index is the one at Parent, or sits in it */
    [[nodiscard]] static bool IsInside(const FWidgetTree& Tree, int32 Index, int32 Parent);

    /** The place after the last widget that sits in the widget at Index */
    [[nodiscard]] static int32 GetEnd(const FWidgetTree& Tree, int32 Index);

    /** Puts each widget right before the widgets in it, as every function here needs them */
    static void Sort(FWidgetTree& Tree);

    /** Base, or Base with a number when a widget has that name; Except is not looked at */
    [[nodiscard]] static FString MakeName(const FWidgetTree& Tree, FStringView Base, int32 Except = IndexNone);

    /** Adds Node as the last widget of Parent, with a name of its own; its place */
    static int32 Add(FWidgetTree& Tree, FWidgetNode Node, int32 Parent);

    /** Removes the widget at Index and the widgets in it */
    static void Remove(FWidgetTree& Tree, int32 Index);

    /** Copies the widget at Index and the widgets in it, right after it; the copy's place */
    static int32 Duplicate(FWidgetTree& Tree, int32 Index);

    /** Puts the widget at Index in Parent as its last one; its new place, the same when it cannot */
    static int32 PutIn(FWidgetTree& Tree, int32 Index, int32 Parent);

    /** Moves the widget at Index by Step among the widgets of its parent; its new place */
    static int32 MoveBy(FWidgetTree& Tree, int32 Index, int32 Step);

private:
    /** The widgets in each widget, by place, and those of the screen in the last list */
    [[nodiscard]] static TArray<TArray<int32>> GetChildren(const FWidgetTree& Tree);

    /** Orders the widgets as Children says; the new place of the widget at Follow */
    static int32 Order(FWidgetTree& Tree, const TArray<TArray<int32>>& Children, int32 Follow);

    /** The place of the list of Parent's widgets in the lists of GetChildren */
    [[nodiscard]] static int32 GetList(const FWidgetTree& Tree, int32 Parent) { return Parent >= 0 ? Parent : Tree.Nodes.Num(); }

    /** Adds a copy of the widget at Index and of the widgets in it to Parent; the copy's place */
    static int32 CopyInto(FWidgetTree& Tree, const TArray<TArray<int32>>& Children, int32 Index, int32 Parent);
};
