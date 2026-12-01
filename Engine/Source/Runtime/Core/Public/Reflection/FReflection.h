#pragma once

#include "Containers/TArray.h"
#include "Math/FColor.h"
#include "Math/FQuat.h"
#include "Math/FVector.h"
#include "Math/FVector2.h"
#include "Reflection/PropertyMarkers.h"
#include "Strings/FString.h"
#include "Templates/TOptional.h"
#include "Templates/Utility.h"

#include <type_traits>

// What a property holds, which tells tools how to show it and saving how to write it
enum class EPropertyKind : uint8
{
    Bool,
    Int32,
    Float,
    String,   // FString
    Vector2,  // FVector2
    Vector,   // FVector
    Rotation, // FQuat, shown as roll, pitch and yaw in degrees
    Color,    // FColor
    AssetId,   // FAssetId, the identity of an asset
    EntityRef, // FEntityRef, an entity of the same world, by its id
    Enum,      // an enum: one of its named values
    Struct,    // a type with properties of its own
};

// The kind of a value type that a property may hold. The types above have one; a module adds
// its own value types by specializing it, as the asset module does for FAssetId. A type
// whose kind the engine cannot write by itself, such as an asset id, also says how it reads
// and writes as text:
//
//     template <> struct TPropertyKind<FAssetId>
//     {
//         static constexpr EPropertyKind Kind = EPropertyKind::AssetId;
//         static FString ToText(const FAssetId& Value) { return Value.ToString(); }
//         static TOptional<FAssetId> FromText(FStringView Text) { return FAssetId::Parse(Text); }
//     };
template <typename ValueType>
struct TPropertyKind;

template <>
struct TPropertyKind<bool>
{
    static constexpr EPropertyKind Kind = EPropertyKind::Bool;
};

template <>
struct TPropertyKind<int32>
{
    static constexpr EPropertyKind Kind = EPropertyKind::Int32;
};

template <>
struct TPropertyKind<float>
{
    static constexpr EPropertyKind Kind = EPropertyKind::Float;
};

template <>
struct TPropertyKind<FString>
{
    static constexpr EPropertyKind Kind = EPropertyKind::String;
};

template <>
struct TPropertyKind<FVector2>
{
    static constexpr EPropertyKind Kind = EPropertyKind::Vector2;
};

template <>
struct TPropertyKind<FVector>
{
    static constexpr EPropertyKind Kind = EPropertyKind::Vector;
};

template <>
struct TPropertyKind<FQuat>
{
    static constexpr EPropertyKind Kind = EPropertyKind::Rotation;
};

template <>
struct TPropertyKind<FColor>
{
    static constexpr EPropertyKind Kind = EPropertyKind::Color;
};

// A value type with a kind of its own
template <typename ValueType>
concept CPropertyValue = requires { TPropertyKind<ValueType>::Kind; };

// One property of a reflected type
struct FPropertyInfo final
{
public: // Functions
    /** The property's value in Object, an instance of the type that has the property */
    template <typename ValueType>
    [[nodiscard]] ValueType& Get(void* Object) const
    {
        return *static_cast<ValueType*>(GetAddress(Object));
    }

    /** The property's value in Object, an instance of the type that has the property */
    template <typename ValueType>
    [[nodiscard]] const ValueType& Get(const void* Object) const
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

    /** The source file and line where the member is declared, or empty and 0 without reflection */
    FString SourceFile;
    int32 SourceLine = 0;

    /** What it holds */
    EPropertyKind Kind = EPropertyKind::Bool;

    /** The type it holds when Kind is Struct; null otherwise */
    const struct FStructInfo* Struct = nullptr;

    /** The enum it holds when Kind is Enum; null otherwise */
    const struct FEnumInfo* Enum = nullptr;

    /** True when the editor may change it: EditAnywhere */
    bool bEditable = false;

    /** True when the editor shows it: EditAnywhere or VisibleAnywhere */
    bool bVisible = false;

    /** True when it is never saved: Transient */
    bool bTransient = false;

    /** True when it is saved only to save games: SaveGame */
    bool bSaveGame = false;

    /** The smallest value the editor accepts, for numbers */
    TOptional<float> ClampMin;

    /** The largest value the editor accepts, for numbers */
    TOptional<float> ClampMax;

    /** The address of the property in an instance of its type */
    void* (*GetAddress)(void* Object) = nullptr;

    /** True when two values of the property's type are equal; null for Struct, which compares property by property */
    bool (*AreValuesEqual)(const void* A, const void* B) = nullptr;

    /** Copies a value of the property's type from From to To; null for Struct, which copies property by property */
    void (*CopyValue)(void* To, const void* From) = nullptr;

    /** The value as text, for a type whose kind says how, such as an asset id; null otherwise */
    FString (*ToText)(const void* Value) = nullptr;

    /** Reads the value from text, for a type whose kind says how; false when the text is not one. Null otherwise */
    bool (*FromText)(void* Value, FStringView Text) = nullptr;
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
    [[nodiscard]] int32 FindName(FStringView ValueName) const
    {
        for (int32 Index = 0; Index < Names.Num(); ++Index)
        {
            if (Names[Index] == ValueName)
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
};

// Reads types at compile time with C++26 reflection. A type is reflected when it has at least
// one MPROPERTY; its description is built once, at first use
//
//     const FStructInfo& Health = FReflection::GetStruct<FHealthComponent>();
//     for (const FPropertyInfo& Property : Health.Properties) { ... Property.Get<float>(&Component) ... }
class FReflection final
{
public: // Functions
    FReflection() = delete;

    /** The description of Type, built at the first call. Empty when the compiler has no reflection */
    template <typename Type>
    [[nodiscard]] static const FStructInfo& GetStruct()
    {
        static const FStructInfo Info = Describe<Type>();
        return Info;
    }

    /** True when Type has at least one MPROPERTY */
    template <typename Type>
    [[nodiscard]] static consteval bool IsReflected()
    {
#if ENGINE_WITH_REFLECTION
        if constexpr (std::is_class_v<Type>)
        {
            for (const std::meta::info Member : std::meta::nonstatic_data_members_of(^^Type, std::meta::access_context::unchecked()))
            {
                if (!std::meta::annotations_of_with_type(Member, ^^FPropertySpecifiers::FProperty).empty())
                {
                    return true;
                }
            }
        }
#endif
        return false;
    }

    /** A property's name for people: "MaxHealth" becomes "Max Health", and a bool's "bVisible" becomes "Visible" */
    [[nodiscard]] static FString MakePropertyDisplayName(FStringView Name, bool bIsBool);

    /** A type's name for people, without its prefix and the word Component: "FSpriteComponent" becomes "Sprite" */
    [[nodiscard]] static FString MakeTypeDisplayName(FStringView Name);

    /** True when Property holds the same value in A and B, two instances of its type; structs compare property by property */
    [[nodiscard]] static bool IsEqual(const FPropertyInfo& Property, const void* A, const void* B);

    /** Copies Property's value from From to To, two instances of its type; structs copy property by property */
    static void Copy(const FPropertyInfo& Property, void* To, const void* From);

    /** Gives Property its default value in Object */
    static void ResetToDefault(const FStructInfo& Struct, const FPropertyInfo& Property, void* Object)
    {
        Copy(Property, Object, Struct.Defaults);
    }

    /** The name of Kind for people, such as "Vector2" or "Entity reference" */
    [[nodiscard]] static constexpr FStringView GetKindName(EPropertyKind Kind)
    {
        switch (Kind)
        {
        case EPropertyKind::Bool:
            return "Bool";
        case EPropertyKind::Int32:
            return "Int32";
        case EPropertyKind::Float:
            return "Float";
        case EPropertyKind::String:
            return "String";
        case EPropertyKind::Vector2:
            return "Vector2";
        case EPropertyKind::Vector:
            return "Vector";
        case EPropertyKind::Rotation:
            return "Rotation";
        case EPropertyKind::Color:
            return "Color";
        case EPropertyKind::AssetId:
            return "Asset";
        case EPropertyKind::EntityRef:
            return "Entity reference";
        case EPropertyKind::Enum:
            return "Enum";
        case EPropertyKind::Struct:
            return "Struct";
        }
        return "";
    }

    /** True when Property holds its default value in Object */
    [[nodiscard]] static bool IsDefault(const FStructInfo& Struct, const FPropertyInfo& Property, const void* Object)
    {
        return IsEqual(Property, Object, Struct.Defaults);
    }

private:
    /** Builds the description of Type from its annotations */
    template <typename Type>
    [[nodiscard]] static FStructInfo Describe();

    /** Copies From to To, two values of ValueType */
    template <typename ValueType>
    static void CopyAs(void* To, const void* From)
    {
        *static_cast<ValueType*>(To) = *static_cast<const ValueType*>(From);
    }

    /** The enum EnumType's description, built once */
    template <typename EnumType>
    [[nodiscard]] static const FEnumInfo& GetEnum()
    {
        static const FEnumInfo Info = DescribeEnum<EnumType>();
        return Info;
    }

    /** Builds the description of the enum EnumType */
    template <typename EnumType>
    [[nodiscard]] static FEnumInfo DescribeEnum()
    {
        FEnumInfo Info;
#if ENGINE_WITH_REFLECTION
        Info.Name = FString(FStringView(std::define_static_string(std::meta::identifier_of(^^EnumType))));
        template for (constexpr std::meta::info Enumerator : std::define_static_array(std::meta::enumerators_of(^^EnumType)))
        {
            Info.Names.Add(FString(FStringView(std::define_static_string(std::meta::identifier_of(Enumerator)))));
            Info.Values.Add(static_cast<int64>([:Enumerator:]));
        }
#endif
        for (const FString& Name : Info.Names)
        {
            Info.DisplayNames.Add(SpaceWords(Name));
        }
        Info.GetValue = [](const void* Value) -> int64
        {
            return static_cast<int64>(*static_cast<const EnumType*>(Value));
        };
        Info.SetValue = [](void* Value, int64 Number)
        {
            *static_cast<EnumType*>(Value) = static_cast<EnumType>(Number);
        };
        return Info;
    }

    /** ValueType's text, by its kind's ToText */
    template <typename ValueType>
    [[nodiscard]] static FString ToTextAs(const void* Value)
    {
        return TPropertyKind<ValueType>::ToText(*static_cast<const ValueType*>(Value));
    }

    /** Reads ValueType from text, by its kind's FromText */
    template <typename ValueType>
    [[nodiscard]] static bool FromTextAs(void* Value, FStringView Text)
    {
        const TOptional<ValueType> Read = TPropertyKind<ValueType>::FromText(Text);
        if (Read.IsSet())
        {
            *static_cast<ValueType*>(Value) = Read.GetValue();
        }
        return Read.IsSet();
    }

    /** True when A and B, two values of ValueType, are equal */
    template <typename ValueType>
    [[nodiscard]] static bool AreEqual(const void* A, const void* B)
    {
        return *static_cast<const ValueType*>(A) == *static_cast<const ValueType*>(B);
    }

    /** Adds spaces where a name's words begin: "MaxHealth" becomes "Max Health" */
    [[nodiscard]] static FString SpaceWords(FStringView Name);

#if ENGINE_WITH_REFLECTION
    /** The address of Member in Object, an instance of Type */
    template <typename Type, std::meta::info Member>
    [[nodiscard]] static void* GetMemberAddress(void* Object)
    {
        return &(static_cast<Type*>(Object)->[:Member:]);
    }

    /** The text of Entity's text specifier of Kind, or empty */
    template <std::meta::info Entity, FPropertySpecifiers::ETextKind Kind>
    [[nodiscard]] static FString GetText()
    {
        FString Text;
        template for (constexpr std::meta::info Annotation : std::define_static_array(std::meta::annotations_of_with_type(Entity, ^^FPropertySpecifiers::FText)))
        {
            constexpr FPropertySpecifiers::FText Specifier = std::meta::extract<FPropertySpecifiers::FText>(Annotation);
            if constexpr (Specifier.Kind == Kind)
            {
                Text = FString(FStringView(Specifier.Value));
            }
        }
        return Text;
    }
#endif
};

template <typename Type>
FStructInfo FReflection::Describe()
{
    FStructInfo Info;
#if ENGINE_WITH_REFLECTION
    static const Type Defaults{};
    Info.Defaults = &Defaults;
    Info.Name = FString(FStringView(std::define_static_string(std::meta::identifier_of(^^Type))));
    const FString TypeDisplayName = GetText<^^Type, FPropertySpecifiers::ETextKind::DisplayName>();
    Info.DisplayName = TypeDisplayName.IsEmpty() ? MakeTypeDisplayName(Info.Name) : TypeDisplayName;

    template for (constexpr std::meta::info Member : std::define_static_array(std::meta::nonstatic_data_members_of(^^Type, std::meta::access_context::unchecked())))
    {
        if constexpr (!std::meta::annotations_of_with_type(Member, ^^FPropertySpecifiers::FProperty).empty())
        {
            using MemberType = typename[:std::meta::type_of(Member):];
            FPropertyInfo Property;
            if constexpr (CPropertyValue<MemberType>)
            {
                Property.Kind = TPropertyKind<MemberType>::Kind;
                Property.AreValuesEqual = &AreEqual<MemberType>;
                Property.CopyValue = &CopyAs<MemberType>;
                if constexpr (requires { TPropertyKind<MemberType>::ToText; })
                {
                    Property.ToText = &ToTextAs<MemberType>;
                    Property.FromText = &FromTextAs<MemberType>;
                }
            }
            else if constexpr (std::is_enum_v<MemberType>)
            {
                Property.Kind = EPropertyKind::Enum;
                Property.AreValuesEqual = &AreEqual<MemberType>;
                Property.CopyValue = &CopyAs<MemberType>;
                Property.Enum = &GetEnum<MemberType>();
            }
            else
            {
                static_assert(IsReflected<MemberType>(), "MPROPERTY is on a member whose type reflection cannot show or save. Use a value type with a TPropertyKind, an enum, or a struct with properties of its own.");
                Property.Kind = EPropertyKind::Struct;
                Property.Struct = &GetStruct<MemberType>();
            }

            Property.Name = FString(FStringView(std::define_static_string(std::meta::identifier_of(Member))));
            const FString MemberDisplayName = GetText<Member, FPropertySpecifiers::ETextKind::DisplayName>();
            Property.DisplayName = MemberDisplayName.IsEmpty() ? MakePropertyDisplayName(Property.Name, Property.Kind == EPropertyKind::Bool) : MemberDisplayName;
            Property.Category = GetText<Member, FPropertySpecifiers::ETextKind::Category>();
            Property.Tooltip = GetText<Member, FPropertySpecifiers::ETextKind::Tooltip>();
            Property.Redirect = GetText<Member, FPropertySpecifiers::ETextKind::Redirect>();
            constexpr std::source_location Location = std::meta::source_location_of(Member);
            Property.SourceFile = FString(FStringView(Location.file_name()));
            Property.SourceLine = static_cast<int32>(Location.line());

            constexpr bool bEditable = !std::meta::annotations_of_with_type(Member, ^^FPropertySpecifiers::FEditAnywhere).empty();
            constexpr bool bVisible = bEditable || !std::meta::annotations_of_with_type(Member, ^^FPropertySpecifiers::FVisibleAnywhere).empty();
            constexpr bool bTransient = !std::meta::annotations_of_with_type(Member, ^^FPropertySpecifiers::FTransient).empty();
            constexpr bool bSaveGame = !std::meta::annotations_of_with_type(Member, ^^FPropertySpecifiers::FSaveGame).empty();
            Property.bEditable = bEditable;
            Property.bVisible = bVisible;
            Property.bTransient = bTransient;
            Property.bSaveGame = bSaveGame;

            template for (constexpr std::meta::info Annotation : std::define_static_array(std::meta::annotations_of_with_type(Member, ^^FPropertySpecifiers::FLimit)))
            {
                constexpr FPropertySpecifiers::FLimit Limit = std::meta::extract<FPropertySpecifiers::FLimit>(Annotation);
                (Limit.bMax ? Property.ClampMax : Property.ClampMin) = Limit.Value;
            }
            Property.GetAddress = &GetMemberAddress<Type, Member>;
            Info.Properties.Add(MoveTemp(Property));
        }
    }
#endif
    return Info;
}
