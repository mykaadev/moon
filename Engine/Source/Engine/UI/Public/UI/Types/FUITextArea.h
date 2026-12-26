#pragma once

#include "Core/CoreMinimal.h"

// The look of a text field with several lines, and what happens to it in this frame
struct FUITextArea final
{
    /** Faint text while the field is empty */
    FStringView Hint;

    /** The lines it has room for at least, and the most it grows to before it scrolls */
    int32 MinLines = 2;
    int32 MaxLines = 8;

    /** Takes the keyboard in this frame, with the cursor at the end */
    bool bFocus = false;

    /** Goes in at the cursor in this frame, in place of what is selected, and the field takes the keyboard; empty for nothing */
    FStringView Insert;

    /** False when the owner of the text takes steps back itself, so that Ctrl Z and Ctrl Y do nothing in the field */
    bool bUndo = true;
};
