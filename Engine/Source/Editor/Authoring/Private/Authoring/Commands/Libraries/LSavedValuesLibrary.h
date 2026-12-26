#pragma once

#include "Authoring/Commands/Types/FValuePath.h"
#include "Core/CoreMinimal.h"

// One value of a file that is neither a table nor a list, with what is known about it
struct FSavedValue final
{
    /** The value */
    const class FTomlNode& Node;

    /** Where it stands */
    const FValuePath& Path;

    /** The property that declares it, or the element of a list property; null when none does */
    const struct FPropertyInfo* Property = nullptr;

    /** False inside a component, a struct or a value of a kind whose type no module has now */
    bool bKnownType = true;
};

// Walks the values in the engine's saved TOML text in their order there, each with the property that declares it
class LSavedValuesLibrary final
{
public: // Types
    /** Gets each value */
    using FVisitor = TFunction<void(const FSavedValue& Value)>;

public: // Functions
    LSavedValuesLibrary() = delete;

    /** Gives Visit the values of Components, the components of an entity; null Types means no type is known */
    static void VisitComponents(const class FTomlNode& Components, const class MComponentRegistry* Types, const FVisitor& Visit);

    /** Gives Visit the values of Root, the text of any other file, whose tables can be registered structs of settings */
    static void VisitFile(const class FTomlNode& Root, const class MComponentRegistry* Types, const FVisitor& Visit);

    /** Gives Visit the values of Table, which Struct declares, or null when no type is known. Outer is where it stands, null at the top */
    static void VisitTable(const class FTomlNode& Table, const FValuePath* Outer, const struct FStructInfo* Struct, bool bKnownType, const FVisitor& Visit);

private: // Functions
    /** Gives Visit Node or the values in it; Property declares it, or null */
    static void VisitValue(const class FTomlNode& Node, const FValuePath& Path, const struct FPropertyInfo* Property, bool bKnownType, const FVisitor& Visit);
};
