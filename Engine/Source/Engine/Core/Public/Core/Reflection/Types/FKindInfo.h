#pragma once

#include "Core/Reflection/Types/FReflectionInfo.h"

// How to reach and copy an object of one type of a kind, known by its address
struct FKindType final
{
    /** The type's description */
    const FStructInfo* Struct = nullptr;

    /** Makes a copy of Object, which the description's Destroy destroys */
    void* (*CopyObject)(const void* Object) = nullptr;

    /** Object as the base struct of the kind */
    void* (*GetBase)(void* Object) = nullptr;
};

// A type that a module added to a kind, with its name in files
struct FKindEntry final
{
    /** The key that holds the name of the type in files */
    static constexpr FStringView TypeKey = "Type";

    /** The name that files hold */
    FString Name;

    /** The names it had before, which files may still hold */
    TArray<FString> OldNames;

    /** The type */
    const FKindType* Type = nullptr;

    /** How many registries added it: a test program may have several */
    int32 Uses = 0;
};

// A kind: a base struct, and the types that a TAnyOf of it can hold; MKindRegistry fills it
class FKindInfo final
{
public: // Functions
    /** A kind without types, whose base struct InGetBase describes */
    explicit FKindInfo(const FStructInfo& (*InGetBase)())
        : GetBaseStruct(InGetBase)
    {
    }

    /** The description of the base struct */
    [[nodiscard]] const FStructInfo& GetBase() const { return GetBaseStruct(); }

    /** The types, in the order they were registered */
    [[nodiscard]] const TArray<FKindEntry>& GetEntries() const { return Entries; }

    /** The type that is or was named Name, in any letter case, or null */
    [[nodiscard]] const FKindEntry* Find(FStringView Name) const;

    /** The entry of the type that Struct describes, or null */
    [[nodiscard]] const FKindEntry* FindByStruct(const FStructInfo& Struct) const;

private: // Functions
    /** Adds and removes the types */
    friend class MKindRegistry;

    /** Adds Entry, or counts one more use when its type is there */
    void Add(FKindEntry Entry);

    /** Takes back one use of the type that Struct describes, and removes it with the last */
    void Remove(const FStructInfo& Struct);

private: // Variables
    /** Describes the base struct; called late, as the struct may hold values of its own kind */
    const FStructInfo& (*GetBaseStruct)();

    /** The types, in the order they were registered */
    TArray<FKindEntry> Entries;
};
