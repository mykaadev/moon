#include "Core/Reflection/Libraries/LReflectionLibrary.h"

#include "Core/Misc/Libraries/LMemoryLibrary.h"
#include "Core/Strings/Libraries/LCharLibrary.h"
#include "Core/Strings/Types/FTextLiteral.h"

FString LReflectionLibrary::MakePropertyDisplayName(FStringView Name, bool bIsBool)
{
    // A bool's b prefix is a naming rule, not part of the name
    if (bIsBool && Name.Len() > 1 && Name[0] == 'b' && LCharLibrary::IsUpper(Name[1]))
    {
        return SpaceWords(Name.RightChop(1));
    }
    return SpaceWords(Name);
}

FString LReflectionLibrary::MakeTypeDisplayName(FStringView Name)
{
    return SpaceWords(GetShortName(Name));
}

FStringView LReflectionLibrary::GetShortName(FStringView Name)
{
    // The letter of each kind, and the ending that some kinds have too
    static constexpr FStringView Kinds[][2] = {
        {"C", "Component"},
        {"B", "Behavior"},
        {"S", "Subsystem"},
        {"A", "Asset"},
        {"L", "Library"},
        {"W", "Widget"},
        {"F", ""},
        {"M", ""},
        {"E", ""},
        {"T", ""},
        {"I", ""},
    };
    for (const auto& [Letter, Ending] : Kinds)
    {
        if (Name.Len() > 1 && Name.StartsWith(Letter) && LCharLibrary::IsUpper(Name[1]))
        {
            const FStringView Short = Name.RightChop(1);
            return !Ending.IsEmpty() && Short.EndsWith(Ending) && Short.Len() > Ending.Len() ? Short.LeftChop(Ending.Len()) : Short;
        }
    }
    return Name;
}

FString LReflectionLibrary::SpaceWords(FStringView Name)
{
    // Word breaks in a name, such as a capital after lowercase
    FString Result;
    for (int32 Index = 0; Index < Name.Len(); ++Index)
    {
        const char Character = Name[Index];
        if (Index > 0)
        {
            const char Before = Name[Index - 1];
            const bool bAfterSmall = LCharLibrary::IsUpper(Character) && LCharLibrary::IsLower(Before);
            const bool bEndsCapitals = LCharLibrary::IsUpper(Character) && (LCharLibrary::IsUpper(Before) || LCharLibrary::IsDigit(Before)) && Index + 1 < Name.Len() && LCharLibrary::IsLower(Name[Index + 1]);
            const bool bNumber = LCharLibrary::IsDigit(Character) && LCharLibrary::IsAlpha(Before);
            if (bAfterSmall || bEndsCapitals || bNumber)
            {
                Result.AppendChar(' ');
            }
        }
        Result.AppendChar(Character);
    }
    return Result;
}

const FPropertyInfo* LReflectionLibrary::FindProperty(const FStructInfo& Struct, FStringView Name)
{
    for (const FPropertyInfo& Property : Struct.Properties)
    {
        if (Property.Name == Name)
        {
            return &Property;
        }
    }
    return nullptr;
}

void LReflectionLibrary::Copy(const FPropertyInfo& Property, void* To, const void* From)
{
    void* const ValueTo = Property.GetAddress(To);
    void* const ValueFrom = Property.GetAddress(const_cast<void*>(From));
    if (Property.Type != EPropertyType::Struct)
    {
        Property.CopyValue(ValueTo, ValueFrom);
        return;
    }
    for (const FPropertyInfo& Inner : Property.Struct->Properties)
    {
        Copy(Inner, ValueTo, ValueFrom);
    }
}

void LReflectionLibrary::Copy(const FStructInfo& Struct, void* To, const void* From)
{
    for (const FCopyStep& Step : Struct.CopySteps)
    {
        uint8* const ValueTo = static_cast<uint8*>(To) + Step.Offset;
        const uint8* const ValueFrom = static_cast<const uint8*>(From) + Step.Offset;
        if (Step.CopyValue != nullptr)
        {
            Step.CopyValue(ValueTo, ValueFrom);
        }
        else
        {
            LMemoryLibrary::Copy(ValueTo, ValueFrom, Step.Size);
        }
    }
}

void LReflectionLibrary::PlanCopy(FStructInfo& Struct)
{
    TArray<FCopyStep>& Steps = Struct.CopySteps;
    const auto Add = [&Steps](int32 Offset, int32 Size, void (*CopyValue)(void*, const void*))
    {
        // Plain values side by side are one step
        if (CopyValue == nullptr && !Steps.IsEmpty() && Steps.Last().CopyValue == nullptr && Steps.Last().Offset + Steps.Last().Size == Offset)
        {
            Steps.Last().Size += Size;
            return;
        }
        FCopyStep& Step = Steps.Emplace();
        Step.Offset = Offset;
        Step.Size = Size;
        Step.CopyValue = CopyValue;
    };
    for (const FPropertyInfo& Property : Struct.Properties)
    {
        if (Property.bTransient)
        {
            continue;
        }
        const void* const Address = Property.GetAddress(const_cast<void*>(Struct.Defaults));
        const int32 Offset = static_cast<int32>(static_cast<const uint8*>(Address) - static_cast<const uint8*>(Struct.Defaults));
        const FPropertyInfo& Value = Property.List != nullptr ? Property.List->Element : Property;
        Struct.bHoldsReferences = Struct.bHoldsReferences || Value.Type == EPropertyType::EntityRef || Value.Type == EPropertyType::AnyOf
            || (Value.Struct != nullptr && Value.Struct->bHoldsReferences);
        if (Property.Type == EPropertyType::Struct)
        {
            for (const FCopyStep& Inner : Property.Struct->CopySteps)
            {
                Add(Offset + Inner.Offset, Inner.Size, Inner.CopyValue);
            }
        }
        else if (Property.PlainSize > 0)
        {
            Add(Offset, Property.PlainSize, nullptr);
        }
        else
        {
            Add(Offset, 0, Property.CopyValue);
        }
    }
}

void LReflectionLibrary::CopyShared(const FStructInfo& ToStruct, void* To, const FStructInfo& FromStruct, const void* From)
{
    for (const FPropertyInfo& Property : ToStruct.Properties)
    {
        const FPropertyInfo* const Source = FindProperty(FromStruct, Property.Name);
        const bool bSameForm = Source != nullptr && Source->Type == Property.Type && Source->Struct == Property.Struct
            && Source->Enum == Property.Enum && Source->Kind == Property.Kind && Source->CopyValue == Property.CopyValue;
        if (!bSameForm)
        {
            continue;
        }
        void* const ValueTo = Property.GetAddress(To);
        const void* const ValueFrom = Source->GetAddress(const_cast<void*>(From));
        if (Property.Type == EPropertyType::Struct)
        {
            CopyShared(*Property.Struct, ValueTo, *Property.Struct, ValueFrom);
        }
        else
        {
            Property.CopyValue(ValueTo, ValueFrom);
        }
    }
}

bool LReflectionLibrary::IsEqual(const FPropertyInfo& Property, const void* A, const void* B)
{
    void* const ValueA = Property.GetAddress(const_cast<void*>(A));
    void* const ValueB = Property.GetAddress(const_cast<void*>(B));
    if (Property.Type != EPropertyType::Struct)
    {
        return Property.AreValuesEqual(ValueA, ValueB);
    }
    for (const FPropertyInfo& Inner : Property.Struct->Properties)
    {
        if (!IsEqual(Inner, ValueA, ValueB))
        {
            return false;
        }
    }
    return true;
}

void LReflectionLibrary::ResolveConditions(FStructInfo& Struct, const TArray<FString>& Conditions)
{
    for (int32 PropertyIndex = 0; PropertyIndex < Struct.Properties.Num(); ++PropertyIndex)
    {
        FPropertyInfo& Property = Struct.Properties[PropertyIndex];
        const FString& Written = Conditions[PropertyIndex];
        if (Written.IsEmpty())
        {
            continue;
        }

        // "bX" and "!bX" read a bool; "Shape == Box | Sphere" reads an enum
        const FStringView Condition = Written.View().TrimStartAndEnd();
        const int32 Equals = Condition.Find("==");
        const bool bNegated = Equals == IndexNone && Condition.StartsWith("!");
        const FStringView SiblingName = Equals != IndexNone ? Condition.Left(Equals).TrimStartAndEnd() : Condition.RightChop(bNegated ? 1 : 0).TrimStartAndEnd();
        for (int32 Index = 0; Index < Struct.Properties.Num(); ++Index)
        {
            if (Struct.Properties[Index].Name == SiblingName)
            {
                Property.ConditionProperty = Index;
            }
        }
        ENGINE_CHECKF(Property.ConditionProperty != IndexNone, "The edit condition '{}' of {}.{} names '{}', which {} does not have.", Written, Struct.Name, Property.Name, SiblingName, Struct.Name);
        if (Property.ConditionProperty == IndexNone)
        {
            continue;
        }
        const FPropertyInfo& Sibling = Struct.Properties[Property.ConditionProperty];
        if (Equals == IndexNone)
        {
            ENGINE_CHECKF(Sibling.Type == EPropertyType::Bool, "The edit condition '{}' of {}.{} reads '{}', which is not a bool. Write 'Name == Value' for an enum.", Written, Struct.Name, Property.Name, SiblingName);
            Property.ConditionValues.Add(bNegated ? 0 : 1);
            continue;
        }
        ENGINE_CHECKF(Sibling.Type == EPropertyType::Enum, "The edit condition '{}' of {}.{} compares '{}', which is not an enum.", Written, Struct.Name, Property.Name, SiblingName);
        if (Sibling.Type != EPropertyType::Enum)
        {
            continue;
        }
        for (const FString& ValueName : FString(Condition.RightChop(Equals + 2)).Split("|", true))
        {
            const FStringView Trimmed = ValueName.View().TrimStartAndEnd();
            const int32 Found = Sibling.Enum->FindName(Trimmed);
            ENGINE_CHECKF(Found != IndexNone, "The edit condition '{}' of {}.{} names '{}', which {} does not have.", Written, Struct.Name, Property.Name, Trimmed, Sibling.Enum->Name);
            if (Found != IndexNone)
            {
                Property.ConditionValues.Add(Sibling.Enum->Values[Found]);
            }
        }
    }
}

bool LReflectionLibrary::IsConditionMet(const FStructInfo& Struct, const FPropertyInfo& Property, const void* Object)
{
    if (Property.ConditionProperty == IndexNone)
    {
        return true;
    }
    const FPropertyInfo& Sibling = Struct.Properties[Property.ConditionProperty];
    const void* const Value = Sibling.GetAddress(const_cast<void*>(Object));
    const int64 Number = Sibling.Type == EPropertyType::Bool ? (*static_cast<const bool*>(Value) ? 1 : 0) : Sibling.Enum->GetValue(Value);
    return Property.ConditionValues.Contains(Number);
}

void LReflectionLibrary::SetTypeName(FMemberList& List, FStringView Name)
{
    List.Info.Name = FString(Name);
    List.Info.DisplayName = MakeTypeDisplayName(Name);
}

void LReflectionLibrary::ApplyTypeSpecifier(FMemberList& List, const FPropertySpecifier& Specifier)
{
    switch (Specifier.Kind)
    {
    case EPropertySpecifier::DisplayName:
        List.Info.DisplayName = FString(Specifier.Text);
        break;
    case EPropertySpecifier::Category:
        List.Info.Category = FString(Specifier.Text);
        break;
    case EPropertySpecifier::Tooltip:
        List.Info.Tooltip = FString(Specifier.Text);
        break;
    case EPropertySpecifier::Shows:
        List.Info.Shows = FString(Specifier.Text);
        break;
    default:
        break;
    }
}

void LReflectionLibrary::BeginProperty(FMemberList& List, FPropertyInfo& Property, FStringView Name)
{
    Property.Name = FString(Name);
    List.Conditions.Add(FString());
}

void LReflectionLibrary::ApplySpecifier(FMemberList& List, FPropertyInfo& Property, const FPropertySpecifier& Specifier)
{
    const FString Text = FString(Specifier.Text);
    switch (Specifier.Kind)
    {
    case EPropertySpecifier::EditAnywhere:
        Property.bEditable = true;
        Property.bVisible = true;
        break;
    case EPropertySpecifier::VisibleAnywhere:
        Property.bVisible = true;
        break;
    case EPropertySpecifier::Transient:
        Property.bTransient = true;
        break;
    case EPropertySpecifier::SaveGame:
        Property.bSaveGame = true;
        break;
    case EPropertySpecifier::Setting:
        Property.bSetting = true;
        break;
    case EPropertySpecifier::Cheat:
        Property.bCheat = true;
        break;
    case EPropertySpecifier::ReadAtStart:
        Property.bReadAtStart = true;
        break;
    case EPropertySpecifier::Preference:
        Property.bPreference = true;
        break;
    case EPropertySpecifier::Category:
        Property.Category = Text;
        break;
    case EPropertySpecifier::DisplayName:
        Property.DisplayName = Text;
        break;
    case EPropertySpecifier::Tooltip:
        Property.Tooltip = Text;
        break;
    case EPropertySpecifier::AutoId:
        Property.bAutoId = true;
        break;
    case EPropertySpecifier::Advanced:
        Property.bAdvanced = true;
        break;
    case EPropertySpecifier::Redirect:
        Property.Redirect = Text;
        break;
    case EPropertySpecifier::AssetType:
        Property.AssetType = Text;
        break;
    case EPropertySpecifier::EditCondition:
        List.Conditions.Last() = Text;
        break;
    case EPropertySpecifier::Units:
        Property.Units = Text;
        break;
    case EPropertySpecifier::MeshPartOf:
        Property.MeshPartOf = Text;
        break;
    case EPropertySpecifier::Options:
        Property.Options = Text;
        break;
    case EPropertySpecifier::Suggestions:
        Property.Options = Text;
        Property.bSuggests = true;
        break;
    case EPropertySpecifier::MultiLine:
        Property.bMultiLine = true;
        break;
    case EPropertySpecifier::Outline:
        Property.bOutline = true;
        break;
    case EPropertySpecifier::Localized:
        ENGINE_CHECKF(!Text.IsEmpty(), "Localized on {}.{} has no category. Write one, such as Localized(\"Items.Names\").", List.Info.Name, Property.Name);
        Property.LocalizedCategory = Text;
        break;
    case EPropertySpecifier::ClampMin:
        Property.ClampMin = Specifier.Number;
        break;
    case EPropertySpecifier::ClampMax:
        Property.ClampMax = Specifier.Number;
        break;
    case EPropertySpecifier::Kind:
    case EPropertySpecifier::Shows:
        // They are for types, not for members
        break;
    }
}

FString LReflectionLibrary::FindSpecifierMistake(const FPropertyInfo& Property)
{
    if (!Property.Options.IsEmpty() && Property.Type != EPropertyType::String)
    {
        return FString::Format("{} is for an FString, not for the type {}.", Property.bSuggests ? "Suggestions" : "Options", GetTypeName(Property.Type));
    }
    if (Property.bMultiLine && Property.Type != EPropertyType::String)
    {
        return FString::Format("MultiLine is for an FString, not for the type {}.", GetTypeName(Property.Type));
    }
    if (Property.bOutline && (Property.List == nullptr || Property.List->Element.Type != EPropertyType::Vector2))
    {
        return FString::Format("Outline is for a TArray<FVector2>, not for the type {}.", GetTypeName(Property.Type));
    }
    if (Property.LocalizedCategory.IsEmpty())
    {
        return {};
    }
    const EPropertyType Held = Property.List != nullptr ? Property.List->Element.Type : Property.Type;
    if (Held != EPropertyType::String)
    {
        return FString::Format("Localized is for an FString or a TArray<FString>, not for the type {}.", GetTypeName(Held));
    }
    if (Property.bSetting)
    {
        return FString("Localized does not go with Setting: a setting holds a choice, and no words for players.");
    }

    // The category stands before the last dot of a key
    if (!FTextLiteral::IsKey(FString::Format("{}.Name", Property.LocalizedCategory)))
    {
        return FString::Format("The category '{}' of Localized must be names with a dot between each, such as Items.Names.", Property.LocalizedCategory);
    }
    return {};
}

void LReflectionLibrary::EndProperty(FMemberList& List, FPropertyInfo& Property)
{
    if (Property.DisplayName.IsEmpty())
    {
        Property.DisplayName = MakePropertyDisplayName(Property.Name, Property.Type == EPropertyType::Bool);
    }
    ENGINE_CHECKF(FindSpecifierMistake(Property).IsEmpty(), "{}.{}: {}", List.Info.Name, Property.Name, FindSpecifierMistake(Property));
    FListInfo* const ListInfo = List.LastList;
    if (ListInfo == nullptr)
    {
        return;
    }
    ListInfo->Element.Name = Property.Name;
    ListInfo->Element.DisplayName = Property.DisplayName;
    ListInfo->Element.Units = Property.Units;
    ListInfo->Element.LocalizedCategory = Property.LocalizedCategory;
    ListInfo->Element.ClampMin = Property.ClampMin;
    ListInfo->Element.ClampMax = Property.ClampMax;
    ListInfo->Element.bEditable = Property.bEditable;
    ListInfo->Element.bVisible = Property.bVisible;
    if (!Property.AssetType.IsEmpty())
    {
        ListInfo->Element.AssetType = Property.AssetType;
    }
    Property.AssetType = ListInfo->Element.AssetType;
}
