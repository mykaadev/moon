#pragma once

#include "Authoring/Texts/Types/FFoundTexts.h"
#include "Core/CoreMinimal.h"

// Finds the texts for players that only the defaults of reflected types hold: a file does not write a value that is the default
class LDefaultTextsLibrary final
{
public: // Functions
    LDefaultTextsLibrary() = delete;

    /** The texts in the defaults of Types and of every type that a value of them can have; Types gets those types too */
    [[nodiscard]] static FFoundTexts Find(TArray<const struct FStructInfo*>& Types);

private: // Functions
    /** Adds the texts of Object, which Struct describes and which stands at Path */
    static void AddObject(FFoundTexts& Found, TArray<const struct FStructInfo*>& Types, const struct FStructInfo& Struct, const void* Object, const FString& Path);

    /** Adds the texts of Value, a value of Property at Path */
    static void AddValue(FFoundTexts& Found, TArray<const struct FStructInfo*>& Types, const struct FPropertyInfo& Property, const void* Value, const FString& Path);
};
