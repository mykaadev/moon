#pragma once

#include "Core/Containers/Types/TArray.h"
#include "Core/Math/Types/FColor.h"
#include "Core/Math/Types/FQuat.h"
#include "Core/Math/Types/FVector.h"
#include "Core/Math/Types/FVector2.h"
#include "Core/Reflection/Types/PropertyMarkers.h"
#include "Core/Reflection/Types/ReflectionTypes.h"
#include "Core/Strings/Types/FString.h"
#include "Core/Templates/Types/TFunction.h"
#include "Core/Templates/Types/TOptional.h"
#include "Core/Templates/Types/Utility.h"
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

    /** The name for people: the DisplayName specifier, or the member's name */
    FString DisplayName;

    /** The group it shows under, or empty */
    FString Category;

    /** The text shown when the mouse rests on it, or empty */
    FString Tooltip;

    /** The member's previous name, which old files may still use, or empty */
    FString Redirect;

    /** The type of asset an asset id may hold, as asset files name it; empty for any type */
    FString AssetType;

    /** The unit a number is in, such as "cm", shown next to it; empty for none */
    FString Units;

    /** The name of the sibling asset id that holds the mesh this part name belongs to */
    FString MeshPartOf;

    /** For a string that people pick from a list: the name of the list, such as "EntityProperties"; empty for all other text */
    FString Options;

    /** For words that players read: their category in the language files, such as "Items.Names"; empty for all other text */
    FString LocalizedCategory;

    /** The index of the sibling bool or enum its edit condition reads; IndexNone for always */
    int32 ConditionProperty = IndexNone;

    /** The values of that property, as numbers, that show it: 1 or 0 for a bool */
    TArray<int64> ConditionValues;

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

    /** The types it can hold when Type is AnyOf; null otherwise */
    const class FKindInfo* Kind = nullptr;

    /** True when the editor may change it: EditAnywhere */
    bool bEditable = false;

    /** True when the editor shows it: EditAnywhere or VisibleAnywhere */
    bool bVisible = false;

    /** True when it is never saved: Transient */
    bool bTransient = false;

    /** True when it is saved only to save games: SaveGame */
    bool bSaveGame = false;

    /** True for a string that tools fill with a new id: AutoId */
    bool bAutoId = false;

    /** True for a string that people also type, where Options only helps: Suggestions */
    bool bSuggests = false;

    /** True for a string whose field shows several lines: MultiLine */
    bool bMultiLine = false;

    /** True for a list of 2D points around an area, which has handles in the viewport: Outline */
    bool bOutline = false;

    /** True when the editor keeps it behind a More button until it is changed: Advanced */
    bool bAdvanced = false;

    /** True for a setting of a settings struct: Setting */
    bool bSetting = false;

    /** True for a setting that is a cheat: Cheat */
    bool bCheat = false;

    /** True for a setting read once, at start: ReadAtStart */
    bool bReadAtStart = false;

    /** True for a setting that is a person's own choice: Preference */
    bool bPreference = false;

    /** The smallest value the editor and a setting accept, for numbers */
    TOptional<float> ClampMin;

    /** The largest value the editor and a setting accept, for numbers */
    TOptional<float> ClampMax;

    /** The address of the property in an instance of its type */
    void* (*GetAddress)(void* Object) = nullptr;

    /** True when two values of the property's type are equal; null for Struct */
    bool (*AreValuesEqual)(const void* A, const void* B) = nullptr;

    /** Copies a value of the property's type from From to To */
    void (*CopyValue)(void* To, const void* From) = nullptr;

    /** The bytes of a value that a copy of its memory copies whole, such as a number; 0 for a value that is more, such as text */
    int32 PlainSize = 0;

    /** The value as text, for a type whose type says how, such as an asset id; null otherwise */
    FString (*ToText)(const void* Value) = nullptr;

    /** Reads the value from text, for a type whose type says how */
    bool (*FromText)(void* Value, FStringView Text) = nullptr;
};

// The elements of a list property (a TArray), and how to reach and change them
struct FListInfo final
{
    /** One element, described as a property whose address is the element itself */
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

// A step of a copy of all properties of a type
struct FCopyStep final
{
    /** Where its first value starts in an instance of the type, in bytes */
    int32 Offset = 0;

    /** The bytes of the plain values that lie there side by side; 0 for one value that CopyValue copies */
    int32 Size = 0;

    /** Copies a value that is not plain */
    void (*CopyValue)(void* To, const void* From) = nullptr;
};

// A reflected type: its name and its properties, in the order they are declared
struct FStructInfo final
{
    /** The type's name, such as "CHealthComponent" */
    FString Name;

    /** The name for people: the DisplayName specifier, or the type's name without its prefix */
    FString DisplayName;

    /** The group its type shows under where a tool offers types, or empty */
    FString Category;

    /** What the type is for, shown when the mouse rests on it, or empty */
    FString Tooltip;

    /** The name of the property whose value tools show in place of the type; empty for a type that shows itself */
    FString Shows;

    /** The properties, in declaration order */
    TArray<FPropertyInfo> Properties;

    /** What copies all properties but the transient ones at once, those of the structs in it too */
    TArray<FCopyStep> CopySteps;

    /** True when a property, also one deeper in it, can refer to an entity */
    bool bHoldsReferences = false;

    /** An instance made by the type's default constructor, whose values are the defaults */
    const void* Defaults = nullptr;

    /** Makes a new instance with its defaults, runs Function on it and destroys it */
    void (*WithNew)(const TFunction<void(void*)>& Function) = nullptr;

    /** Makes a new instance with its defaults; MStructObject keeps and destroys it */
    void* (*MakeNew)() = nullptr;

    /** Destroys an instance that MakeNew made */
    void (*Destroy)(void* Object) = nullptr;
};
