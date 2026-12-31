#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Style/Types/FUIIcon.h"
#include "UI/Types/UITypes.h"

// What a menu row shows at its left
enum class EUIMenuMark : uint8
{
    None,
    Check, // An open panel, or an option that is on
    Dot,   // The current choice among several, such as the layout
    SwitchOn,  // A full box: on, and others can be too
    SwitchOff, // An empty box
    ChoiceOn,  // A full circle: the one of several that is on
    ChoiceOff, // An empty circle
    FoldOpen,   // An arrow down: the rows under it show
    FoldClosed, // An arrow to the right
};

// A row of a menu
struct FUIMenuRow final
{
    /** What tells it from the other rows of the menu */
    FStringView Id;

    /** Its text, and its color */
    FStringView Title;
    EUITone Tone = EUITone::Normal;

    /** The text at its right, such as its keys; empty for none */
    FStringView Note;

    /** The small tag after its text; empty for none */
    FStringView Badge;

    /** The picture at its left, which takes the place of the mark; the chosen row is then filled */
    FUIIcon Icon = EUIIcon::None;

    /** Its mark */
    EUIMenuMark Mark = EUIMenuMark::None;

    /** False when it cannot be chosen */
    bool bEnabled = true;

    /** True when the menu stays open after it is chosen */
    bool bKeepsOpen = false;

    /** True for a row that opens another menu */
    bool bOpensMenu = false;
};
