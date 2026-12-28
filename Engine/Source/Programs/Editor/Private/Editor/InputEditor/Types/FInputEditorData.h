#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/InputEditor/Types/InputEditorTypes.h"
#include "EditorFramework/AssetEditors/Types/FOpenAssetFile.h"
#include "Input/Subsystems/SInputSubsystem.h"
#include "Input/Types/FInputActionSet.h"

// The input editor's state. Its library writes it; its view reads it to draw
struct FInputEditorData final : FOpenAssetFile
{
    /** What the file says, with a change that is being made */
    FInputActionSet Set;

    /** The chosen context, by name */
    FString Context;

    /** The chosen action of that context, by name */
    FString Action;

    /** The chosen key of that action, or IndexNone */
    int32 Key = IndexNone;

    /** The list that was clicked last, which F2 and Del work on */
    EInputList List = EInputList::Contexts;

    /** The list whose chosen row is being named, or the new row at its end */
    TOptional<EInputList> Naming;

    /** True while the name is for a new row */
    bool bNamingNew = false;

    /** True until the name's field took the keyboard */
    bool bNameFocus = false;

    /** The key that waits for its input to be pressed; unset when none does */
    TOptional<int32> Waiting;

    /** True when the mouse was over the waiting key in the last frame */
    bool bOverWaiting = false;

    /** The devices and actions as the file has them, to try them in the editor */
    TUniquePtr<SInputSubsystem> Tried;

    /** How much longer each action of the chosen context stays lit, in seconds, in their order */
    TArray<float> Glow;
};
