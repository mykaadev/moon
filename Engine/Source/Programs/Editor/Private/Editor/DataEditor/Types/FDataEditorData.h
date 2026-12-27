#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "Core/Reflection/Objects/MStructObject.h"

// One data file of the table
struct FDataEditorFile final
{
    /** The file */
    FAssetId Asset;

    /** Its name */
    FString Name;

    /** Its values, with a change that is being made */
    MStructObject Values;

    /** True when the file belongs to a module, so its values only show */
    bool bReadOnly = false;
};

// The data editor's state. Its library writes it; its view reads it to draw
struct FDataEditorData final
{
    /** The file that is open, and its asset type: a data file, or a type whose files all hold one struct */
    FAssetId Asset;
    FName Type;

    /** The struct whose values it holds; null while it holds none */
    const FStructInfo* Struct = nullptr;

    /** Why the file shows no values; empty when it does, or holds nothing yet */
    FString Problem;

    /** Every file of the same type and struct, by name, the open one included */
    TArray<FDataEditorFile> Files;

    /** The file with a change that is not saved yet, or IndexNone */
    int32 Changed = IndexNone;

    /** The registry's change count when the table last looked for changed files */
    uint64 SeenChanges = 0;
};
