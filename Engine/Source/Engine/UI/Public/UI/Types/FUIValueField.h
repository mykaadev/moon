#pragma once

#include "Core/CoreMinimal.h"
#include "UI/Types/UITypes.h"

// The look and the check of a field that writes its value once
struct FUIValueField final
{
    /** Faint text while the field is empty */
    FStringView Hint;

    /** The font of the text */
    EUIFont Font = EUIFont::Text;

    /** Takes the keyboard in this frame */
    bool bFocus = false;

    /** Says why a typed text cannot be the value; Enter waits until it can */
    TFunction<TResult<void>(FStringView)> Check;
};
