#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "Input/Data/FInputActionSet.h"
#include "Input/MInput.h"
#include "InputEditor/InputEditorTypes.h"

// The input editor's state. Its library writes it; its view reads it to draw
struct FInputEditorData final
{
    /** The .input asset that is open; invalid when none is */
    FAssetId Asset;

    /** What the file says, with a change that is being made */
    FInputActionSet Set;

    /** The comment at the top of the file, which a change keeps */
    FString Comment;

    /** Why the file cannot be read; empty when it can */
    FString Problem;

    /** The chosen context, by name */
    FString Context;

    /** The chosen action of that context, by name */
    FString Action;

    /** The chosen key of that action, or IndexNone */
    int32 Key = IndexNone;

    /** The list that was clicked last, which F2 and Del work on */
    EInputList List = EInputList::Contexts;

    /** True while Set has a change that the file does not have yet, such as while a value is dragged */
    bool bChanged = false;

    /** The list whose chosen row is being named, or the new row at its end */
    TOptional<EInputList> Naming;

    /** True while the name is for a new row */
    bool bNamingNew = false;

    /** True until the name's field took the keyboard */
    bool bNameFocus = false;

    /** The name as typed so far */
    FString NameDraft;

    /** The key that waits for its input to be pressed, the number of keys for a new one; unset when none does */
    TOptional<int32> Waiting;

    /** True when the mouse was over the waiting key in the last frame, so a click there is the input to take */
    bool bOverWaiting = false;

    /** The devices and the actions as the file has them, to try them in the editor; made when the view first draws */
    TUniquePtr<MInput> Tried;

    /** How much longer each action of the chosen context stays lit, in seconds, in their order */
    TArray<float> Glow;
};
