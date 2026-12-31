#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Style/Types/FUIIcon.h"
#include "GameUI/Types/FWidgetSlot.h"
#include "GameUI/Types/GameUITypes.h"

// What a widget of a screen shows: a kind, to which any module can add types. To make a widget of your own, derive a struct from this
// one or from a type of GameWidgets.h. The editor then offers it, and its properties are its fields
struct MSTRUCT(Kind, DisplayName("Widget")) FWidgetContent
{
    /** Virtual, so that a widget of any type can be held */
    virtual ~FWidgetContent() = default;

    /** Draws it. The background of its style is there already, and the widgets inside it come after */
    virtual void Draw([[maybe_unused]] const struct FWidgetDrawing& Drawing) const {}

    /** The words that it shows, to be translated and filled with values; null when it shows none */
    [[nodiscard]] virtual const FString* FindText() const { return nullptr; }

    /** Adds the names that it reads, so that components and the editor can give their values. Those in its words are found without it */
    virtual void AddNames([[maybe_unused]] TArray<FWidgetBindingName>& Names) const {}

    /** True for a widget that the mouse and the keys can choose */
    [[nodiscard]] virtual bool IsButton() const { return false; }

    /** True for a widget that a mouse button or a finger can hold. A press that goes down on it is its own until it goes up, so the game does not see it */
    [[nodiscard]] virtual bool TakesPresses() const { return IsButton(); }

    /** Runs in each frame that Hold holds it, before the game reads its actions: it can drive them in Input */
    virtual void OnHeld([[maybe_unused]] const struct FWidgetHold& Hold, [[maybe_unused]] class SInputSubsystem& Input) const {}

    /** The size of what it holds, in units of the screen: it is used where the size of the widget is 0. Words need no code for it */
    [[nodiscard]] virtual FVector2 Measure([[maybe_unused]] const class FWidgetValues& Values) const { return FVector2(); }

    /** Adds the boxes that the widgets inside it are placed in: they all show once in each. Without code that is once, in its own Box */
    virtual void PlaceInside(const FWidgetRect& Box, [[maybe_unused]] const class FWidgetValues& Values, TArray<FWidgetSlot>& Slots) const { Slots.Add(FWidgetSlot(Box)); }

    /** The width of a box that PlaceInside adds, when the widget is Width wide */
    [[nodiscard]] virtual float GetInsideWidth(float Width) const { return Width; }

    /** True for a widget that cuts what is inside it at its edges, and scrolls when that is higher than it is */
    [[nodiscard]] virtual bool Scrolls() const { return false; }

    /** True for a widget that is made to hold others, so the editor adds a new widget inside it */
    [[nodiscard]] virtual bool HoldsWidgets() const { return false; }

    /** The size that the editor gives a new one; 0 for one that fits what it holds */
    [[nodiscard]] virtual FVector2 GetNewSize() const { return FVector2(200.0f, 100.0f); }

    /** Gives a new one something to show; Name is the name of the widget */
    virtual void StartNew([[maybe_unused]] FStringView Name) {}

    /** Its icon in the editor */
    [[nodiscard]] virtual FUIIcon GetIcon() const { return EUIIcon::Code; }
};
