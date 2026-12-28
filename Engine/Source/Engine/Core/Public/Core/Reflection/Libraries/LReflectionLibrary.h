#pragma once

#include "Core/Containers/Types/TArray.h"
#include "Core/Math/Types/FColor.h"
#include "Core/Math/Types/FQuat.h"
#include "Core/Math/Types/FVector.h"
#include "Core/Math/Types/FVector2.h"
#include "Core/Reflection/Types/FKindInfo.h"
#include "Core/Reflection/Types/FReflectionInfo.h"
#include "Core/Reflection/Types/PropertyMarkers.h"
#include "Core/Reflection/Types/ReflectionTypes.h"
#include "Core/Strings/Types/FString.h"
#include "Core/Templates/Types/TOptional.h"
#include "Core/Templates/Types/Utility.h"

#include <type_traits>
#include <utility>

// One type's description while the build's table fills it in
class FMemberList final
{
public: // Functions
    explicit FMemberList(FStructInfo& InInfo)
        : Info(InInfo)
    {
    }

private: // Variables
    friend class LReflectionLibrary;

    /** The description being filled in */
    FStructInfo& Info;

    /** The edit condition of each property, in order */
    TArray<FString> Conditions;

    /** The list storage of the last property added, when it is a list */
    FListInfo* LastList = nullptr;
};

// Describes reflected types from the tables the build writes, each once
class LReflectionLibrary final
{
public: // Functions
    LReflectionLibrary() = delete;

    /** The description of Type, built at the first call */
    template <typename Type>
    [[nodiscard]] static const FStructInfo& GetStruct()
    {
        static const FStructInfo Info = Describe<Type>();
        return Info;
    }

    /** The enum EnumType's description: its values and names */
    template <typename EnumType>
    [[nodiscard]] static const FEnumInfo& GetEnum()
    {
        static const FEnumInfo Info = DescribeEnum<EnumType>();
        return Info;
    }

    /** The kind of BaseType: the types that a TAnyOf of it can hold */
    template <typename BaseType>
    [[nodiscard]] static const FKindInfo& GetKind()
    {
        return GetKindStorage<BaseType>();
    }

    /** How to handle objects of Type, a type of the kind of BaseType */
    template <typename BaseType, typename Type>
    [[nodiscard]] static const FKindType& GetKindType()
    {
        static const FKindType KindType = DescribeKindType<BaseType, Type>();
        return KindType;
    }

    /** A property's name for people: "MaxHealth" becomes "Max Health" */
    [[nodiscard]] static FString MakePropertyDisplayName(FStringView Name, bool bIsBool);

    /** A type's name without the letter and the ending that say its kind: "CBody3DComponent" becomes "Body3D". Files
     * hold this name, so a type can change its kind and old files still open */
    [[nodiscard]] static FStringView GetShortName(FStringView Name);

    /** A type's name for people, without what says its kind: "CBody3DComponent" becomes "Body 3D" */
    [[nodiscard]] static FString MakeTypeDisplayName(FStringView Name);

    /** True when Property holds the same value in A and B; structs compare property by property */
    [[nodiscard]] static bool IsEqual(const FPropertyInfo& Property, const void* A, const void* B);

    /** Copies Property's value from From to To, two instances of its type */
    static void Copy(const FPropertyInfo& Property, void* To, const void* From);

    /** Copies every property but the transient ones from From to To, two instances of the type of Struct */
    static void Copy(const FStructInfo& Struct, void* To, const void* From);

    /** Copies to To each property that its type and the type of From have under one name and with one form */
    static void CopyShared(const FStructInfo& ToStruct, void* To, const FStructInfo& FromStruct, const void* From);

    /** What is wrong with the specifiers of Property, a sentence; empty for nothing */
    [[nodiscard]] static FString FindSpecifierMistake(const FPropertyInfo& Property);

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
        case EPropertyType::AnyOf:
            return "Any of a kind";
        }
        return "";
    }

    /** True when the editor shows Property of Struct for Object, by its EditCondition */
    [[nodiscard]] static bool IsConditionMet(const FStructInfo& Struct, const FPropertyInfo& Property, const void* Object);

    /** True when Property holds its default value in Object */
    [[nodiscard]] static bool IsDefault(const FStructInfo& Struct, const FPropertyInfo& Property, const void* Object)
    {
        return IsEqual(Property, Object, Struct.Defaults);
    }

private:
    template <typename, typename, auto>
    friend struct TReflectedMember;

    /** Adds types to the kinds */
    friend class MKindRegistry;

    /** The kind of BaseType, to add types to */
    template <typename BaseType>
    [[nodiscard]] static FKindInfo& GetKindStorage()
    {
        static FKindInfo Kind(&GetStruct<BaseType>);
        return Kind;
    }

    /** Fills in how to handle objects of Type, a type of the kind of BaseType */
    template <typename BaseType, typename Type>
    [[nodiscard]] static FKindType DescribeKindType()
    {
        FKindType KindType;
        KindType.Struct = &GetStruct<Type>();
        KindType.CopyObject = [](const void* Object) -> void*
        {
            return new Type(*static_cast<const Type*>(Object));
        };
        KindType.GetBase = [](void* Object) -> void*
        {
            return static_cast<BaseType*>(static_cast<Type*>(Object));
        };
        return KindType;
    }

    /** Builds the description of Type from the build's table */
    template <typename Type>
    [[nodiscard]] static FStructInfo Describe();

    /** The build's table of Type: its name and properties; a link error names a type with none */
    template <typename Type>
    static void DescribeMembers(FMemberList& List);

    /** The build's table of the enum EnumType: its values' names and values */
    template <typename EnumType>
    static void DescribeEnumerators(FEnumInfo& Info);

    /** Adds the property Member of Type, with what its value type says */
    template <typename Type, auto Member>
    [[nodiscard]] static FPropertyInfo& AddProperty(FMemberList& List);

    /** Gives the type its name and what its MSTRUCT says */
    template <typename... SpecifierTypes>
    static void SetType(FMemberList& List, FStringView Name, const SpecifierTypes&... Specifiers)
    {
        SetTypeName(List, Name);
        (ApplyTypeSpecifier(List, Specifiers), ...);
    }

    /** Gives Property its name and what its MPROPERTY says */
    template <typename... SpecifierTypes>
    static void SetProperty(FMemberList& List, FPropertyInfo& Property, FStringView Name, const SpecifierTypes&... Specifiers)
    {
        BeginProperty(List, Property, Name);
        (ApplySpecifier(List, Property, Specifiers), ...);
        EndProperty(List, Property);
    }

    /** Names the type; its display name follows unless a specifier gives one */
    static void SetTypeName(FMemberList& List, FStringView Name);

    /** Applies a type's specifier: its display name, category or tooltip */
    static void ApplyTypeSpecifier(FMemberList& List, const FPropertySpecifier& Specifier);

    /** Starts the facts of Property */
    static void BeginProperty(FMemberList& List, FPropertyInfo& Property, FStringView Name);

    /** Applies one specifier to Property */
    static void ApplySpecifier(FMemberList& List, FPropertyInfo& Property, const FPropertySpecifier& Specifier);

    /** Ends the facts of Property: its display name, its edit condition and a list's element */
    static void EndProperty(FMemberList& List, FPropertyInfo& Property);

    /** Fills in what Property holds and how to compare and copy it, for a value of ValueType */
    template <typename ValueType>
    static void DescribeValue(FPropertyInfo& Property);

    /** Finds the sibling and values each edit condition reads; checks each names a bool or enum */
    static void ResolveConditions(FStructInfo& Struct, const TArray<FString>& Conditions);

    /** Fills in how to copy all properties of Struct at once */
    static void PlanCopy(FStructInfo& Struct);

    /** True when ValueType is a TArray */
    template <typename ValueType>
    [[nodiscard]] static consteval bool IsList()
    {
        return TListOf<ValueType>::bList;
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

    /** Makes a new Type with its defaults on the heap */
    template <typename Type>
    [[nodiscard]] static void* MakeNewObject()
    {
        return new Type();
    }

    /** Destroys Object, a Type that MakeNewObject made */
    template <typename Type>
    static void DestroyObject(void* Object)
    {
        delete static_cast<Type*>(Object);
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

    /** True when two TArrays have equal counts and equal elements; structs compare by property */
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
            if constexpr (IsPropertyValue<ElementType> || std::is_enum_v<ElementType>)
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

    /** Builds the description of the enum EnumType */
    template <typename EnumType>
    [[nodiscard]] static FEnumInfo DescribeEnum()
    {
        FEnumInfo Info;
        DescribeEnumerators<EnumType>(Info);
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

    /** The address of Member in Object, an instance of Type */
    template <typename Type, auto Member>
    [[nodiscard]] static void* GetMemberAddress(void* Object)
    {
        return &(static_cast<Type*>(Object)->*Member);
    }

    /** The element description and functions of the list Member of Type, made once */
    template <typename Type, auto Member>
    [[nodiscard]] static FListInfo& GetListStorage()
    {
        static FListInfo List;
        return List;
    }
};

// Gives the build's tables Member of Type, which may be private: an explicit instantiation may name it
template <typename TagType, typename Type, auto Member>
struct TReflectedMember final
{
    friend FPropertyInfo& ReachMember(TagType, FMemberList& List)
    {
        return LReflectionLibrary::AddProperty<Type, Member>(List);
    }
};

template <typename Type>
FStructInfo LReflectionLibrary::Describe()
{
    FStructInfo Info;
    static const Type Defaults = Type();
    Info.Defaults = &Defaults;
    Info.WithNew = &RunOnNew<Type>;
    Info.MakeNew = &MakeNewObject<Type>;
    Info.Destroy = &DestroyObject<Type>;
    FMemberList List(Info);
    DescribeMembers<Type>(List);
    ResolveConditions(Info, List.Conditions);
    PlanCopy(Info);
    return Info;
}

template <typename Type, auto Member>
FPropertyInfo& LReflectionLibrary::AddProperty(FMemberList& List)
{
    using MemberType = std::remove_cvref_t<decltype(std::declval<Type&>().*Member)>;
    FPropertyInfo& Property = List.Info.Properties.Emplace();
    DescribeValue<MemberType>(Property);
    Property.GetAddress = &GetMemberAddress<Type, Member>;
    List.LastList = nullptr;

    // A list's element shows and checks its values as the member says
    if constexpr (IsList<MemberType>())
    {
        using ElementType = typename TListOf<MemberType>::ElementType;
        static_assert(!IsList<ElementType>(), "A list of lists cannot be a property. Put the inner list in a struct.");
        FListInfo& ListInfo = GetListStorage<Type, Member>();
        DescribeValue<ElementType>(ListInfo.Element);
        ListInfo.Element.GetAddress = &GetSelf;
        ListInfo.GetNum = &GetListNum<ElementType>;
        ListInfo.GetElement = &GetListElement<ElementType>;
        ListInfo.SetNum = &SetListNum<ElementType>;
        ListInfo.MoveElement = &MoveListElement<ElementType>;
        Property.List = &ListInfo;
        Property.AreValuesEqual = &AreListsEqual<ElementType>;
        List.LastList = &ListInfo;
    }
    return Property;
}

template <typename ValueType>
void LReflectionLibrary::DescribeValue(FPropertyInfo& Property)
{
    if constexpr (std::is_trivially_copyable_v<ValueType>)
    {
        Property.PlainSize = static_cast<int32>(sizeof(ValueType));
    }
    if constexpr (IsPropertyValue<ValueType>)
    {
        Property.Type = TPropertyType<ValueType>::Type;
        Property.AreValuesEqual = &AreEqual<ValueType>;
        Property.CopyValue = &CopyAs<ValueType>;
        if constexpr (requires { TPropertyType<ValueType>::ToText; })
        {
            Property.ToText = &ToTextAs<ValueType>;
            Property.FromText = &FromTextAs<ValueType>;
        }
        if constexpr (requires { TPropertyType<ValueType>::GetKind; })
        {
            Property.Kind = &TPropertyType<ValueType>::GetKind();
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
        Property.Type = EPropertyType::Struct;
        Property.Struct = &GetStruct<ValueType>();
    }
}
