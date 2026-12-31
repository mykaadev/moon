#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Reflection/Types/FPropertyTarget.h"
#include "World/Types/ComponentsTypes.h"
#include "World/Types/FEntity.h"
#include "World/Types/FEntityProperty.h"

class MComponentRegistry;

// Reads the properties of entities by a path that starts with the component, such as "Transform.Local.Location.Z"
class LEntityPropertiesLibrary final
{
public: // Functions
    LEntityPropertiesLibrary() = delete;

    /** The property Path names on Entity, also in a list, such as "Sprite.Tint" or "Path.Stops[0].Wait" */
    [[nodiscard]] static TResult<FPropertyTarget> Find(const MComponentRegistry& Types, FEntity Entity, FStringView Path);

    /** The property that Path names on every entity with that component; one number of a vector with .X, .Y or .Z */
    [[nodiscard]] static TResult<FEntityProperty> Parse(const MComponentRegistry& Types, FStringView Path);

    /** The value of Property on Entity, or null when Entity does not have the component */
    [[nodiscard]] static const void* FindValue(const FEntityProperty& Property, FEntity Entity);

    /** The number at Value, a value of Property: 1 or 0 for a bool, and 0 for what is no number */
    [[nodiscard]] static float ReadNumber(const FEntityProperty& Property, const void* Value);

    /** What Path names on Entity as text, such as "12.5", "true" or the name of a value of an enum */
    [[nodiscard]] static TResult<FString> ReadText(FEntity Entity, FStringView Path);

    /** Sets what Path names on Entity to what Text says, as ReadText gives it. Runs OnValidate of its behaviors */
    static TResult<void> WriteText(FEntity Entity, FStringView Path, FStringView Text);

    /** True when what Path names on Entity compares with Than as How says. Faster than to read its text, so fit for every step */
    [[nodiscard]] static TResult<bool> Compare(FEntity Entity, FStringView Path, EComparison How, FStringView Than);

    /** True when Value and Than compare as How says: as numbers when both are, or else as texts, of which none is more or less */
    [[nodiscard]] static bool Compare(FStringView Value, EComparison How, FStringView Than);

    /** True when Value and Than compare as How says */
    [[nodiscard]] static bool Compare(float Value, EComparison How, float Than);

    /** The path of each property of the types of Types that a person sees in the editor and that ReadText reads, in the order of the types.
     *  With bVectors also those of whole vectors, such as a velocity */
    [[nodiscard]] static TArray<FString> GetPaths(const MComponentRegistry& Types, bool bVectors = false);

private: // Functions
    /** What Path names on Entity, and in OutProperty how to read it; an error when it has no such thing */
    [[nodiscard]] static TResult<const void*> FindShown(FEntity Entity, FStringView Path, const FEntityProperty*& OutProperty);

    /** Adds the paths of the properties of Struct to Paths, each after Prefix, with bVectors also those of whole vectors */
    static void AddPaths(TArray<FString>& Paths, const FStructInfo& Struct, FStringView Prefix, bool bVectors);
};
