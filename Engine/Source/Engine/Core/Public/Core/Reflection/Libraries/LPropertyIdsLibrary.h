#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Reflection/Types/FReflectionInfo.h"

// Fills the properties that MPROPERTY(AutoId) marks
class LPropertyIdsLibrary final
{
public: // Functions
    LPropertyIdsLibrary() = delete;

    /** A new id for a file: eight letters and digits */
    [[nodiscard]] static FString Make();

    /** Gives each empty AutoId in Object, an instance of Struct, a new id, also in its lists; and each one that an earlier element of its list has too */
    static void Fill(const FStructInfo& Struct, void* Object);

private: // Functions
    /** Fills what Value, one of Property, holds */
    static void FillValue(const FPropertyInfo& Property, void* Value);

    /** Gives the elements of List, a list of structs, new ids where an earlier one has the same */
    static void SeparateElements(const FListInfo& Info, void* List);
};
