#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "Input/Data/FInputActionSet.h"

// Reads .input files into an FInputActionSet, and names value types and triggers as files write them
//
//     TResult<FInputActionSet> Actions = FInputActionFile::Load(Application.GetAssetRegistry(), ActionsId);
class FInputActionFile final
{
public: // Functions
    FInputActionFile() = delete;

    /** Reads the .input asset Id of Assets: its contexts, actions and bindings. Fails when it is missing, is not an .input file, or does not parse */
    [[nodiscard]] static TResult<FInputActionSet> Load(const class MAssetRegistry& Assets, FAssetId Id);

    /** Reads an .input file. FileName is used in error messages */
    [[nodiscard]] static TResult<FInputActionSet> Parse(FStringView Text, FStringView FileName);

    /** The name of Type as written in files, such as "Axis2D" */
    [[nodiscard]] static FStringView GetTypeName(EInputValueType Type);

    /** The name of Trigger as written in files, such as "Pressed" */
    [[nodiscard]] static FStringView GetTriggerName(EInputTrigger Trigger);

private:
    /** Reads the context table Table named Name; Path names it in errors. Types keeps the type of each action read so far, which every context must agree with */
    [[nodiscard]] static TResult<FInputContextDesc> ReadContext(
        const class FTomlNode& Table, FStringView Name, const FString& Path, TMap<FString, EInputValueType>& Types);

    /** Reads the action table Table named Name; Path names it in errors */
    [[nodiscard]] static TResult<FInputActionDesc> ReadAction(const class FTomlNode& Table, FStringView Name, const FString& Path);

    /** Reads one binding table of an action of type ActionType; Path names the action in errors */
    [[nodiscard]] static TResult<FInputBinding> ReadBinding(const class FTomlNode& Table, const FString& Path, EInputValueType ActionType);

    /** The first key of Table that is not in Allowed, or empty when all are allowed */
    [[nodiscard]] static TOptional<FString> FindUnknownKey(const class FTomlNode& Table, TArrayView<const FStringView> Allowed);

    /** The index of Name in Names, compared without regard to case, or IndexNone */
    [[nodiscard]] static int32 FindName(TArrayView<const FStringView> Names, FStringView Name);
};
