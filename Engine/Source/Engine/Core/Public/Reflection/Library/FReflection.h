#pragma once

#include "Containers/TArray.h"
#include "Math/FColor.h"
#include "Math/FQuat.h"
#include "Math/FVector.h"
#include "Math/FVector2.h"
#include "Reflection/Data/FReflectionInfo.h"
#include "Reflection/PropertyMarkers.h"
#include "Reflection/ReflectionTypes.h"
#include "Strings/FString.h"
#include "Templates/TOptional.h"
#include "Templates/Utility.h"

#include <type_traits>

// Reads types at compile time with C++26 reflection. A type is reflected when it, or a class it
// derives from, has at least one MPROPERTY; its description is built once, at first use, and lists
// the properties it inherits first. A property holds a value type, an enum, a reflected struct, or
// a TArray of one of these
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

    /** The enum EnumType's description, built at the first call: its values and their names. Empty when the compiler has no reflection */
    template <typename EnumType>
    [[nodiscard]] static const FEnumInfo& GetEnum()
    {
        static const FEnumInfo Info = DescribeEnum<EnumType>();
        return Info;
    }

    /** True when Type, or a class it derives from, has at least one MPROPERTY */
    template <typename Type>
    [[nodiscard]] static consteval bool IsReflected()
    {
#if ENGINE_WITH_REFLECTION
        if constexpr (std::is_class_v<Type>)
        {
            for (const std::meta::info Member : GetMembers(^^Type))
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

    /** The property of Struct named Name, or null when it has none */
    [[nodiscard]] static const FPropertyInfo* FindProperty(const FStructInfo& Struct, FStringView Name);

    /** Gives Property its default value in Object */
    static void ResetToDefault(const FStructInfo& Struct, const FPropertyInfo& Property, void* Object)
    {
        Copy(Property, Object, Struct.Defaults);
    }

    /** The name of Type for people, such as "Vector2" or "Entity reference" */
    [[nodiscard]] static constexpr FStringView GetTypeName(EPropertyType Type)
    {
        switch (Type)
        {
        case EPropertyType::Bool:
            return "Bool";
        case EPropertyType::Int32:
            return "Int32";
        case EPropertyType::Float:
            return "Float";
        case EPropertyType::String:
            return "String";
        case EPropertyType::Vector2:
            return "Vector2";
        case EPropertyType::Vector:
            return "Vector";
        case EPropertyType::Rotation:
            return "Rotation";
        case EPropertyType::Color:
            return "Color";
        case EPropertyType::AssetId:
            return "Asset";
        case EPropertyType::EntityRef:
            return "Entity reference";
        case EPropertyType::Enum:
            return "Enum";
        case EPropertyType::Curve:
            return "Curve";
        case EPropertyType::Name:
            return "Name";
        case EPropertyType::Struct:
            return "Struct";
        case EPropertyType::List:
            return "List";
        }
        return "";
    }

    /** True when the editor shows Property of Struct for Object: it has no EditCondition, or the sibling it reads holds one of its values */
    [[nodiscard]] static bool IsConditionMet(const FStructInfo& Struct, const FPropertyInfo& Property, const void* Object);

    /** True when Property holds its default value in Object */
    [[nodiscard]] static bool IsDefault(const FStructInfo& Struct, const FPropertyInfo& Property, const void* Object)
    {
        return IsEqual(Property, Object, Struct.Defaults);
    }

private:
#if ENGINE_WITH_REFLECTION
    /** The data members of Type, with those of its base classes first, so a type shows what it inherits */
    [[nodiscard]] static consteval std::vector<std::meta::info> GetMembers(std::meta::info Type)
    {
        std::vector<std::meta::info> Members;
        for (const std::meta::info Base : std::meta::bases_of(Type, std::meta::access_context::unchecked()))
        {
            for (const std::meta::info Member : GetMembers(std::meta::type_of(Base)))
            {
                Members.push_back(Member);
            }
        }
        for (const std::meta::info Member : std::meta::nonstatic_data_members_of(Type, std::meta::access_context::unchecked()))
        {
            Members.push_back(Member);
        }
        return Members;
    }
#endif

    /** Builds the description of Type from its annotations */
    template <typename Type>
    [[nodiscard]] static FStructInfo Describe();

    /** Fills in what Property holds and how to compare and copy it, for a value of ValueType */
    template <typename ValueType>
    static void DescribeValue(FPropertyInfo& Property);

    /** Finds the sibling that each property's edit condition reads, and the values that show it; Conditions holds each property's condition as written, at the same index, empty for always. Checks that each condition names a bool or an enum value of Struct */
    static void ResolveConditions(FStructInfo& Struct, const TArray<FString>& Conditions);

    /** True when ValueType is a TArray */
    template <typename ValueType>
    [[nodiscard]] static consteval bool IsList()
    {
#if ENGINE_WITH_REFLECTION
        return std::meta::has_template_arguments(std::meta::dealias(^^ValueType)) && std::meta::template_of(std::meta::dealias(^^ValueType)) == ^^TArray;
#else
        return false;
#endif
    }

    /** The address of a list element, which is its own value */
    [[nodiscard]] static void* GetSelf(void* Object) { return Object; }

    /** The number of elements of List, a TArray of ElementType */
    template <typename ElementType>
    [[nodiscard]] static int32 GetListNum(const void* List)
    {
        return static_cast<const TArray<ElementType>*>(List)->Num();
    }

    /** The element of List, a TArray of ElementType, at Index */
    template <typename ElementType>
    [[nodiscard]] static void* GetListElement(void* List, int32 Index)
    {
        return &(*static_cast<TArray<ElementType>*>(List))[Index];
    }

    /** Makes a new Type with its defaults, runs Function on it and destroys it */
    template <typename Type>
    static void RunOnNew(const TFunction<void(void*)>& Function)
    {
        Type Object = Type();
        Function(&Object);
    }

    /** Grows or shrinks List, a TArray of ElementType, to Count elements */
    template <typename ElementType>
    static void SetListNum(void* List, int32 Count)
    {
        static_cast<TArray<ElementType>*>(List)->SetNum(Count);
    }

    /** Moves the element of List, a TArray of ElementType, from the index From to the index To */
    template <typename ElementType>
    static void MoveListElement(void* List, int32 From, int32 To)
    {
        TArray<ElementType>& Elements = *static_cast<TArray<ElementType>*>(List);
        ElementType Moved = MoveTemp(Elements[From]);
        Elements.RemoveAt(From);
        Elements.Insert(MoveTemp(Moved), To);
    }

    /** True when A and B, two TArrays of ElementType, have as many elements and each pair is equal; struct elements compare property by property */
    template <typename ElementType>
    [[nodiscard]] static bool AreListsEqual(const void* A, const void* B)
    {
        const TArray<ElementType>& ListA = *static_cast<const TArray<ElementType>*>(A);
        const TArray<ElementType>& ListB = *static_cast<const TArray<ElementType>*>(B);
        if (ListA.Num() != ListB.Num())
        {
            return false;
        }
        for (int32 Index = 0; Index < ListA.Num(); ++Index)
        {
            if constexpr (CPropertyValue<ElementType> || std::is_enum_v<ElementType>)
            {
                if (!(ListA[Index] == ListB[Index]))
                {
                    return false;
                }
            }
            else
            {
                for (const FPropertyInfo& Inner : GetStruct<ElementType>().Properties)
                {
                    if (!IsEqual(Inner, &ListA[Index], &ListB[Index]))
                    {
                        return false;
                    }
                }
            }
        }
        return true;
    }

    /** Copies From to To, two values of ValueType */
    template <typename ValueType>
    static void CopyAs(void* To, const void* From)
    {
        *static_cast<ValueType*>(To) = *static_cast<const ValueType*>(From);
    }

    /** Builds the description of the enum EnumType. A value named Count only counts the others, so it is left out */
    template <typename EnumType>
    [[nodiscard]] static FEnumInfo DescribeEnum()
    {
        FEnumInfo Info;
#if ENGINE_WITH_REFLECTION
        Info.Name = FString(FStringView(std::define_static_string(std::meta::identifier_of(^^EnumType))));
        template for (constexpr std::meta::info Enumerator : std::define_static_array(std::meta::enumerators_of(^^EnumType)))
        {
            if constexpr (std::meta::identifier_of(Enumerator) != "Count")
            {
                Info.Names.Add(FString(FStringView(std::define_static_string(std::meta::identifier_of(Enumerator)))));
                Info.Values.Add(static_cast<int64>([:Enumerator:]));
            }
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

    /** ValueType's text, by its type's ToText */
    template <typename ValueType>
    [[nodiscard]] static FString ToTextAs(const void* Value)
    {
        return TPropertyType<ValueType>::ToText(*static_cast<const ValueType*>(Value));
    }

    /** Reads ValueType from text, by its type's FromText */
    template <typename ValueType>
    [[nodiscard]] static bool FromTextAs(void* Value, FStringView Text)
    {
        const TOptional<ValueType> Read = TPropertyType<ValueType>::FromText(Text);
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

    /** The element description and functions of the list Member of Type, made once */
    template <typename Type, std::meta::info Member>
    [[nodiscard]] static FListInfo& GetListStorage()
    {
        static FListInfo List;
        return List;
    }

    /** The text of Entity's text specifier of Type, or empty */
    template <std::meta::info Entity, FPropertySpecifiers::ETextType Type>
    [[nodiscard]] static FString GetText()
    {
        FString Text;
        template for (constexpr std::meta::info Annotation : std::define_static_array(std::meta::annotations_of_with_type(Entity, ^^FPropertySpecifiers::FText)))
        {
            constexpr FPropertySpecifiers::FText Specifier = std::meta::extract<FPropertySpecifiers::FText>(Annotation);
            if constexpr (Specifier.Type == Type)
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
    TArray<FString> Conditions;
#if ENGINE_WITH_REFLECTION
    static const Type Defaults = Type();
    Info.Defaults = &Defaults;
    Info.WithNew = &RunOnNew<Type>;
    Info.Name = FString(FStringView(std::define_static_string(std::meta::identifier_of(^^Type))));
    const FString TypeDisplayName = GetText<^^Type, FPropertySpecifiers::ETextType::DisplayName>();
    Info.DisplayName = TypeDisplayName.IsEmpty() ? MakeTypeDisplayName(Info.Name) : TypeDisplayName;

    template for (constexpr std::meta::info Member : std::define_static_array(GetMembers(^^Type)))
    {
        if constexpr (!std::meta::annotations_of_with_type(Member, ^^FPropertySpecifiers::FProperty).empty())
        {
            using MemberType = typename[:std::meta::type_of(Member):];
            FPropertyInfo Property;
            DescribeValue<MemberType>(Property);

            Property.Name = FString(FStringView(std::define_static_string(std::meta::identifier_of(Member))));
            const FString MemberDisplayName = GetText<Member, FPropertySpecifiers::ETextType::DisplayName>();
            Property.DisplayName = MemberDisplayName.IsEmpty() ? MakePropertyDisplayName(Property.Name, Property.Type == EPropertyType::Bool) : MemberDisplayName;
            Property.Category = GetText<Member, FPropertySpecifiers::ETextType::Category>();
            Property.Tooltip = GetText<Member, FPropertySpecifiers::ETextType::Tooltip>();
            Property.Redirect = GetText<Member, FPropertySpecifiers::ETextType::Redirect>();
            Property.Units = GetText<Member, FPropertySpecifiers::ETextType::Units>();
            Property.MeshPartOf = GetText<Member, FPropertySpecifiers::ETextType::MeshPartOf>();
            Conditions.Add(GetText<Member, FPropertySpecifiers::ETextType::EditCondition>());
            if (const FString AssetType = GetText<Member, FPropertySpecifiers::ETextType::AssetType>(); !AssetType.IsEmpty())
            {
                Property.AssetType = AssetType;
            }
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
            constexpr bool bSetting = !std::meta::annotations_of_with_type(Member, ^^FPropertySpecifiers::FSetting).empty();
            constexpr bool bCheat = !std::meta::annotations_of_with_type(Member, ^^FPropertySpecifiers::FCheat).empty();
            constexpr bool bReadAtStart = !std::meta::annotations_of_with_type(Member, ^^FPropertySpecifiers::FReadAtStart).empty();
            Property.bSetting = bSetting;
            Property.bCheat = bCheat;
            Property.bReadAtStart = bReadAtStart;

            template for (constexpr std::meta::info Annotation : std::define_static_array(std::meta::annotations_of_with_type(Member, ^^FPropertySpecifiers::FLimit)))
            {
                constexpr FPropertySpecifiers::FLimit Limit = std::meta::extract<FPropertySpecifiers::FLimit>(Annotation);
                (Limit.bMax ? Property.ClampMax : Property.ClampMin) = Limit.Value;
            }
            Property.GetAddress = &GetMemberAddress<Type, Member>;

            // A list's element shows and checks its values as the member says
            if constexpr (IsList<MemberType>())
            {
                using ElementType = typename[:std::meta::template_arguments_of(std::meta::dealias(^^MemberType))[0]:];
                static_assert(!IsList<ElementType>(), "A list of lists cannot be a property. Put the inner list in a struct.");
                FListInfo& List = GetListStorage<Type, Member>();
                DescribeValue<ElementType>(List.Element);
                List.Element.Name = Property.Name;
                List.Element.DisplayName = Property.DisplayName;
                List.Element.Units = Property.Units;
                List.Element.ClampMin = Property.ClampMin;
                List.Element.ClampMax = Property.ClampMax;
                List.Element.bEditable = Property.bEditable;
                List.Element.bVisible = Property.bVisible;
                if (!Property.AssetType.IsEmpty())
                {
                    List.Element.AssetType = Property.AssetType;
                }
                Property.AssetType = List.Element.AssetType;
                List.Element.GetAddress = &GetSelf;
                List.GetNum = &GetListNum<ElementType>;
                List.GetElement = &GetListElement<ElementType>;
                List.SetNum = &SetListNum<ElementType>;
                List.MoveElement = &MoveListElement<ElementType>;
                Property.List = &List;
                Property.AreValuesEqual = &AreListsEqual<ElementType>;
            }
            Info.Properties.Add(MoveTemp(Property));
        }
    }
#endif
    ResolveConditions(Info, Conditions);
    return Info;
}

template <typename ValueType>
void FReflection::DescribeValue(FPropertyInfo& Property)
{
    if constexpr (CPropertyValue<ValueType>)
    {
        Property.Type = TPropertyType<ValueType>::Type;
        Property.AreValuesEqual = &AreEqual<ValueType>;
        Property.CopyValue = &CopyAs<ValueType>;
        if constexpr (requires { TPropertyType<ValueType>::ToText; })
        {
            Property.ToText = &ToTextAs<ValueType>;
            Property.FromText = &FromTextAs<ValueType>;
        }
        if constexpr (requires { TPropertyType<ValueType>::GetRequiredType; })
        {
            Property.GetRequiredType = &TPropertyType<ValueType>::GetRequiredType;
        }
        if constexpr (requires { TPropertyType<ValueType>::AssetType; })
        {
            Property.AssetType = FString(TPropertyType<ValueType>::AssetType);
        }
    }
    else if constexpr (std::is_enum_v<ValueType>)
    {
        Property.Type = EPropertyType::Enum;
        Property.AreValuesEqual = &AreEqual<ValueType>;
        Property.CopyValue = &CopyAs<ValueType>;
        Property.Enum = &GetEnum<ValueType>();
    }
    else if constexpr (IsList<ValueType>())
    {
        Property.Type = EPropertyType::List;
        Property.CopyValue = &CopyAs<ValueType>;
    }
    else
    {
        static_assert(IsReflected<ValueType>(), "MPROPERTY is on a member whose type reflection cannot show or save. Use a value type with a TPropertyType, an enum, a struct with properties of its own, or a TArray of one of these.");
        Property.Type = EPropertyType::Struct;
        Property.Struct = &GetStruct<ValueType>();
    }
}
