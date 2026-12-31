#pragma once

#include "Core/CoreMinimal.h"
#include "GameUI/Types/FWidgetButton.h"
#include "GameUI/Types/FWidgetPlace.h"
#include "GameUI/Types/FWidgetTree.h"
#include "GameUI/Types/FWidgetValues.h"

// What a layout places, and on what
struct FWidgetLayoutInput final
{
    /** The widgets */
    const FWidgetTree& Tree;

    /** Their words in the language of the player */
    const class MWidgetWords& Words;

    /** What the game gives */
    const FWidgetBindings& Given;

    /** What components have */
    const FWidgetBindings& Found;

    /** Translates the texts of both */
    const class SLocalizationSubsystem& Localization;

    /** The size of the canvas, in points */
    FVector2 Size;

    /** Points per unit of the screen */
    float Scale = 1.0f;

    /** The size of words in the style of a widget, in units of the screen */
    TFunction<FVector2(const FWidgetNode& Node, FStringView Words)> MeasureText;

    /** The part of the canvas that no notch covers, in points; no size for all of it */
    FWidgetRect Safe;
};

// Where the widgets of a screen are: laid out for each drawing, with the button that has the focus and how far lists are scrolled
class MWidgetLayout final
{
public: // Types
    /** How far a widget that scrolls is scrolled */
    struct FScroll final
    {
        /** Its Id */
        uint64 Id = 0;

        /** Its place in the last layout; IndexNone when it was not in it */
        int32 Place = IndexNone;

        /** How far it is scrolled, in units of the screen */
        float Offset = 0.0f;

        /** The height of what is inside it, in units of the screen */
        float Height = 0.0f;

        /** Its own height, in units of the screen */
        float Shown = 0.0f;
    };

public: // Functions
    /** Places the widgets of Input. The box of each stays in it only until the next call */
    void Arrange(const FWidgetLayoutInput& Input);

    /** Forgets every place, as for a new tree; the button that has the focus gets it back by its name */
    void Reset();

    /** The places, in the order that they are drawn */
    [[nodiscard]] const TArray<FWidgetPlace>& GetPlaces() const { return Places; }

    /** The values that the widget at Place reads */
    [[nodiscard]] const FWidgetValues& GetValues(const FWidgetPlace& Place) const { return Values[Place.Values]; }

    /** The box that cuts what is at Place, or null */
    [[nodiscard]] const FWidgetRect* FindClip(const FWidgetPlace& Place) const { return Place.Clip != IndexNone ? &Clips[Place.Clip] : nullptr; }

    /** The widgets that scroll */
    [[nodiscard]] const TArray<FScroll>& GetScrolls() const { return Scrolls; }

    /** The first place of the widget at Node of the tree, or IndexNone */
    [[nodiscard]] int32 FindPlace(int32 Node) const;

    /** The topmost shown place at Point for which Matches is true, or IndexNone */
    [[nodiscard]] int32 FindAt(FVector2 Point, const TFunction<bool(const FWidgetPlace&)>& Matches) const;

    /** The topmost widget at Point that a press can hold, or IndexNone. With bFinger a list that has more than it shows counts too */
    [[nodiscard]] int32 FindHoldableAt(FVector2 Point, bool bFinger) const;

    /** The shown place with the Id Id, or IndexNone */
    [[nodiscard]] int32 FindById(uint64 Id) const;

    /** The topmost button at Point, or IndexNone */
    [[nodiscard]] int32 FindButtonAt(FVector2 Point) const;

    /** What the button at Place is; an empty one for IndexNone */
    [[nodiscard]] FWidgetButton GetButton(int32 Place) const;

    /** The place that has the focus, or IndexNone */
    [[nodiscard]] int32 GetFocused() const { return Focused; }

    /** True when the widget at Place has the focus, or sits in the one that has it */
    [[nodiscard]] bool IsFocused(int32 Place) const;

    /** Gives the focus to the button at Place */
    void Focus(int32 Place);

    /** Gives the focus to the button Name, in the item Item of a list; before the first layout, as soon as there is one */
    void Focus(FStringView Name, int32 Item);

    /** Takes the focus away */
    void ClearFocus();

    /** Moves the focus Step buttons on among the shown ones, around the ends, and shows it */
    void MoveFocus(int32 Step);

    /** Moves the focus to the nearest button in Direction, and shows it; it stays when there is none */
    void MoveFocusTowards(FVector2 Direction);

    /** Scrolls the widget at Point by Turn of the mouse wheel; the next layout shows it */
    void Scroll(FVector2 Point, float Turn);

    /** True when a widget at Point has more than it shows, so the wheel scrolls it */
    [[nodiscard]] bool CanScrollAt(FVector2 Point) const;

    /** Scrolls the nearest list around the place At, or at it, by Units; false when none there has more than it shows */
    bool ScrollAround(int32 At, float Units);

private: // Types
    /** Where widgets are placed */
    struct FInside final
    {
        /** The place around them; IndexNone for the screen */
        int32 Parent = IndexNone;

        /** The item that they show, or IndexNone */
        int32 Item = IndexNone;

        /** The values that they read */
        int32 Values = 0;

        /** The box that cuts them, or IndexNone */
        int32 Clip = IndexNone;

        /** The Id that theirs are made of */
        uint64 Id = 0;

        /** The box, in units of the screen */
        FWidgetRect Box;

        /** True while the box stands for the whole screen: it is the safe area, and a widget that fills it reaches the edges of the picture */
        bool bWholeScreen = false;

        /** False when the box is out of the one that cuts it, so nobody sees them */
        bool bInView = true;
    };

private: // Functions
    /** True when what is at Place scrolls, and has more than it shows */
    [[nodiscard]] bool HasMore(const FWidgetPlace& Place) const;

    /** The part of the screen that nothing covers, in units */
    [[nodiscard]] static FWidgetRect GetSafeBox(const FWidgetLayoutInput& Input);

    /** True when Node covers the whole picture, also what a notch covers */
    [[nodiscard]] static bool CoversScreen(const FWidgetNode& Node, const FInside& Inside);

    /** What a widget or an item is known by: its Index in what Outer stands for */
    [[nodiscard]] static uint64 MakeId(uint64 Outer, int32 Index);

    /** Places every widget, in units of the screen */
    void PlaceAll(const FWidgetLayoutInput& Input);

    /** Places the widgets from First to before End, which sit in Inside */
    void PlaceNodes(const FWidgetLayoutInput& Input, int32 First, int32 End, const FInside& Inside);

    /** Places the widget at Node, without what is inside it; its place */
    int32 PlaceNode(const FWidgetLayoutInput& Input, int32 Node, const FInside& Inside);

    /** Places the widgets from First to before End in each box of the widget at Place */
    void PlaceInside(const FWidgetLayoutInput& Input, int32 First, int32 End, int32 Place, const FInside& Inside);

    /** How the widget Id at Place is scrolled, where what is inside it is Height high */
    [[nodiscard]] const FScroll& UpdateScroll(uint64 Id, int32 Place, float Height);

    /** Finds the button that has the focus among the new places, or the one that is best in its stead */
    void FindFocused();

    /** Scrolls so that the button that has the focus shows; true when that moved something */
    [[nodiscard]] bool ShowFocused();

    /** True when the widget at Place shows and is a button */
    [[nodiscard]] bool IsShownButton(int32 Place) const;

private: // Variables
    /** The widgets that were laid out; null before the first time */
    const FWidgetTree* Tree = nullptr;

    /** The places, each parent before what is inside it */
    TArray<FWidgetPlace> Places;

    /** What the widgets read: that of components, that of the game, then that of each item */
    TArray<FWidgetValues> Values;

    /** The boxes that cut widgets */
    TArray<FWidgetRect> Clips;

    /** How far lists are scrolled, also those that do not show now */
    TArray<FScroll> Scrolls;

    /** The place that has the focus, or IndexNone */
    int32 Focused = IndexNone;

    /** What the widget that has the focus was, to find it in the next layout */
    FWidgetPlace FocusedBefore;

    /** The button that gets the focus in the next layout; without a name for none */
    FWidgetButton Wanted;

    /** True until the next layout shows the button that has the focus */
    bool bShowFocus = false;
};
