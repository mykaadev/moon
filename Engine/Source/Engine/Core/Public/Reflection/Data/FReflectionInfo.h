#pragma once

#include "Containers/TArray.h"
#include "Math/FColor.h"
#include "Math/FQuat.h"
#include "Math/FVector.h"
#include "Math/FVector2.h"
#include "Reflection/PropertyMarkers.h"
#include "Reflection/ReflectionTypes.h"
#include "Strings/FString.h"
#include "Templates/TFunction.h"
#include "Templates/TOptional.h"
#include "Templates/Utility.h"
#include <type_traits>

// One property of a reflected type
struct FPropertyInfo final
{
public: // Functions
    /** The property's value in Object, an instance of the type that has the property */
    template <typename ValueType>
    [[nodiscard]] ValueType& GetValue(void* Object) const
    {
        return *static_cast<ValueType*>(GetAddress(Object));
    }

    /** The property's value in Object, an instance of the type that has the property */
    template <typename ValueType>
    [[nodiscard]] const ValueType& GetValue(const void* Object) const
    {
        return *static_cast<const ValueType*>(GetAddress(const_cast<void*>(Object)));
    }

public: // Variables
    /** The member's name, such as "MaxHealth" */
    FString Name;

    /** The name for people: the DisplayName specifier, or the member's name with spaces, such as "Max Health" */
    FString DisplayName;

    /** The group it shows under, or empty */
    FString Category;

    /** The text shown when the mouse rests on it, or empty */
    FString Tooltip;

    /** The member's previous name, which old files may still use, or empty */
    FString Redirect;

    /** For an asset id, the type of asset it may hold, by the name .meta files write, such as "Texture"; empty for any type */
    FString AssetType;

    /** The unit a number is in, such as "cm", shown next to it; empty for none */
    FString Units;

    /** For a string that names a part of a mesh: the name of the sibling asset id that holds the mesh; empty otherwise */
    FString MeshPartOf;

    /** The index, among its struct's properties, of the bool or enum that its edit condition reads; IndexNone for always */
    int32 ConditionProperty = IndexNone;

    /** The values of that property, as numbers, that show it: 1 or 0 for a bool */
    TArray<int64> ConditionValues;

    /** The source file and line where the member is declared, or empty and 0 without reflection */
    FString SourceFile;
    int32 SourceLine = 0;

    /** What it holds */
    EPropertyType Type = EPropertyType::Bool;

    /** For an entity reference: the type of behavior the entity must have; null for any entity */
    const struct FStructInfo& (*GetRequiredType)() = nullptr;

    /** The type it holds when Type is Struct; null otherwise */
    const struct FStructInfo* Struct = nullptr;

    /** The enum it holds when Type is Enum; null otherwise */
    const struct FEnumInfo* Enum = nullptr;

    /** Its elements and how to change their number when Type is List; null otherwise */
    const struct FListInfo* List = nullptr;

    /** True when the editor may change it: EditAnywhere */
    bool bEditable = false;

    /** True when the editor shows it: EditAnywhere or VisibleAnywhere */
    bool bVisible = false;

    /** True when it is never saved: Transient */
    bool bTransient = false;

    /** True when it is saved only to save games: SaveGame */
    bool bSaveGame = false;

    /** True for a setting of a settings struct: Setting */
    bool bSetting = false;

    /** True for a setting that is a cheat: Cheat */
    bool bCheat = false;

    /** True for a setting read once, at start: ReadAtStart */
    bool bReadAtStart = false;

    /** The smallest value the editor accepts, for numbers */
    TOptional<float> ClampMin;

    /** The largest value the editor accepts, for numbers */
    TOptional<float> ClampMax;

    /** The address of the property in an instance of its type */
    void* (*GetAddress)(void* Object) = nullptr;

    /** True when two values of the property's type are equal; null for Struct, which compares property by property. A list compares its count, then each element */
    bool (*AreValuesEqual)(const void* A, const void* B) = nullptr;

    /** Copies a value of the property's type from From to To; null for Struct, which copies property by property */
    void (*CopyValue)(void* To, const void* From) = nullptr;

    /** The value as text, for a type whose type says how, such as an asset id; null otherwise */
    FString (*ToText)(const void* Value) = nullptr;

    /** Reads the value from text, for a type whose type says how; false when the text is not one. Null otherwise */
    bool (*FromText)(void* Value, FStringView Text) = nullptr;
};

// The elements of a list property (a TArray), and how to reach and change them without naming
// the element type:
//
//     const FListInfo& Meshes = *Property.List;
//     void* const List = Property.GetAddress(&Component);
//     for (int32 Index = 0; Index < Meshes.GetNum(List); ++Index) { ... Meshes.GetElement(List, Index) ... }
struct FListInfo final
{
    /** One element, described as a property whose address is the element itself, with the list's asset type, limits and units */
    FPropertyInfo Element;

    /** The number of elements of List */
    int32 (*GetNum)(const void* List) = nullptr;

    /** The element of List at Index */
    void* (*GetElement)(void* List, int32 Index) = nullptr;

    /** Grows or shrinks List to Count elements; new ones have their defaults */
    void (*SetNum)(void* List, int32 Count) = nullptr;

    /** Moves the element of List at From to To, keeping the others in order */
    void (*MoveElement)(void* List, int32 From, int32 To) = nullptr;
};

// A reflected enum: its name, and its values with their names, in the order they are declared
struct FEnumInfo final
{
    /** The enum's name, such as "ERockSize" */
    FString Name;

    /** Each value's name, such as "Large" */
    TArray<FString> Names;

    /** Each value's name for people, with spaces between its words */
    TArray<FString> DisplayNames;

    /** Each value, as a number */
    TArray<int64> Values;

    /** The value of a variable of the enum, as a number */
    int64 (*GetValue)(const void* Value) = nullptr;

    /** Sets a variable of the enum to a number */
    void (*SetValue)(void* Value, int64 Number) = nullptr;

    /** The index of the value Number among Values, or IndexNone */
    [[nodiscard]] int32 Find(int64 Number) const
    {
        for (int32 Index = 0; Index < Values.Num(); ++Index)
        {
            if (Values[Index] == Number)
            {
                return Index;
            }
        }
        return IndexNone;
    }

    /** The index of the value named ValueName, or IndexNone */
    [[nodiscard]] int32 FindName(FStringView ValueName, ECaseSensitivity Case = ECaseSensitivity::Sensitive) const
    {
        for (int32 Index = 0; Index < Names.Num(); ++Index)
        {
            if (Names[Index].Equals(ValueName, Case))
            {
                return Index;
            }
        }
        return IndexNone;
    }
};

// A reflected type: its name and its properties, in the order they are declared
struct FStructInfo final
{
    /** The type's name, such as "FHealthComponent" */
    FString Name;

    /** The name for people: the DisplayName specifier, or the type's name without its prefix and Component, with spaces */
    FString DisplayName;

    /** The properties, in declaration order */
    TArray<FPropertyInfo> Properties;

    /** An instance made by the type's default constructor, whose values are the defaults */
    const void* Defaults = nullptr;

    /** Makes a new instance with its defaults, runs Function on it and destroys it */
    void (*WithNew)(const TFunction<void(void*)>& Function) = nullptr;
};
