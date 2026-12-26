#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Toml/Types/FTomlNode.h"

struct FStructInfo;

// A table in the text of an asset file, and the type that its values are of
struct FAssetTable final
{
    /** What people call it, such as the name of a widget; empty for none */
    FString Name;

    /** The table */
    FTomlNode Table;

    /** The type whose properties its keys are; null when no module has that type now */
    const FStructInfo* Struct = nullptr;

    /** The category of its words, in place of the one that Localized gives; empty to keep that one */
    FString Category;

    /** The property that Name alone stands for, such as Text of a widget; empty for none */
    FString MainProperty;
};
