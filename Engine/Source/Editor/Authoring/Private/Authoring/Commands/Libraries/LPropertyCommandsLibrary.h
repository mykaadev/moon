#pragma once

#include "Core/Commands/Types/CommandsTypes.h"
#include "Core/CoreMinimal.h"
#include "Core/Reflection/Types/FPropertyTarget.h"

// What the commands that read and set the properties of entities and of assets share
class LPropertyCommandsLibrary final
{
public: // Functions
    LPropertyCommandsLibrary() = delete;

    /** The properties of Object, an instance of Struct, one row for each */
    [[nodiscard]] static FCommandTable List(const FStructInfo& Struct, const void* Object);

    /** The value of Target for a person, that of a struct as an inline table */
    [[nodiscard]] static FString Write(const FPropertyTarget& Target);

    /** The value that Path names in Object, an instance of Struct, or all of them for an empty path */
    [[nodiscard]] static TResult<FCommandResult> Get(const FStructInfo& Struct, void* Object, FStringView Path);

    /** Gives Target, at Path, the value that Text holds. A value that is not of its form, or outside its limits, changes nothing */
    [[nodiscard]] static TResult<void> Set(const FPropertyTarget& Target, FStringView Path, FStringView Text);

    /** Text as files write a value of Property: the name of an asset becomes its id, and a text or a word needs no quotation marks */
    [[nodiscard]] static TResult<FString> ReadWords(const class MAssetRegistry& Assets, const FPropertyInfo& Property, const FString& Text);

private: // Functions
    /** Value, one of Property, for a person */
    [[nodiscard]] static FString Write(const FPropertyInfo& Property, const void* Value);
};
