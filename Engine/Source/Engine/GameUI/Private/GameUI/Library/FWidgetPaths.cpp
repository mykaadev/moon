#include "GameUI/Library/FWidgetPaths.h"

#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "GameUI/MWidget.h"
#include "Strings/Library/FTextFormat.h"
#include "World/MWorld.h"

// Drawings between two searches of the whole world for a component that nothing has
static constexpr int32 WaitAfterMiss = 15;

TArray<FWidgetBindingName> FWidgetPaths::GetNames(const FWidgetTree& Tree)
{
    TArray<FWidgetBindingName> Names;
    for (const FWidgetNode& Node : Tree.Nodes)
    {
        for (const FString& Name : FTextFormat::GetPlaceholders(Node.Text))
        {
            AddName(Names, Name, EWidgetBinding::Text);
        }
        AddName(Names, Node.Value, EWidgetBinding::Number);
        AddName(Names, Node.Visible.StartsWith("!") ? FStringView(Node.Visible).Mid(1) : FStringView(Node.Visible), EWidgetBinding::Flag);
        AddName(Names, Node.Color, EWidgetBinding::Color);
        AddName(Names, Node.Follow, EWidgetBinding::Point);
        if (Node.Object.Widget != nullptr)
        {
            TArray<FWidgetBindingName> Own;
            Node.Object.Widget->AddNames(Own);
            for (const FWidgetBindingName& Name : Own)
            {
                AddName(Names, Name.Name, Name.Type);
            }
        }
    }
    return Names;
}

void FWidgetPaths::AddName(TArray<FWidgetBindingName>& Names, FStringView Name, EWidgetBinding Type)
{
    const bool bKnown = Names.ContainsByPredicate([Name, Type](const FWidgetBindingName& Known)
    {
        return Known.Type == Type && Known.Name == Name;
    });
    if (!Name.IsEmpty() && !bKnown)
    {
        Names.Emplace(Name, Type);
    }
}

TResult<TOptional<FWidgetPath>> FWidgetPaths::Parse(const FWidgetBindingName& Binding, const MComponentRegistry& Types)
{
    FWidgetPath Path;
    Path.Binding = Binding;
    const FStringView Name = Binding.Name;
    const int32 Slash = Binding.Type == EWidgetBinding::Number ? Name.FindChar('/') : IndexNone;
    const TResult<FWidgetSource> Value = ParseSource(Slash == IndexNone ? Name : Name.Left(Slash), Types);
    ENGINE_RETURN_IF_ERROR(Value);
    Path.Value = *Value;
    if (Path.Value.Type == nullptr)
    {
        return TOptional<FWidgetPath>();
    }
    ENGINE_RETURN_IF_ERROR(CheckType(Path.Value, Binding.Type, Name));
    if (Slash != IndexNone)
    {
        const TResult<FWidgetSource> Whole = ParseSource(Name.Mid(Slash + 1), Types);
        ENGINE_RETURN_IF_ERROR(Whole);
        Path.Whole = *Whole;
        if (Path.Whole.Type == nullptr)
        {
            return MakeError("No component has '{}'.", Name.Mid(Slash + 1).TrimStart());
        }
        ENGINE_RETURN_IF_ERROR(CheckType(Path.Whole, Binding.Type, Name));
    }
    return TOptional<FWidgetPath>(Path);
}

TResult<FWidgetSource> FWidgetPaths::ParseSource(FStringView Text, const MComponentRegistry& Types)
{
    FWidgetSource Source;
    const TArray<FString> Parts = FString(Text.TrimStartAndEnd()).Split(".");
    const FComponentType* const Type = Parts.Num() > 1 ? Types.FindByAnyName(Parts[0]) : nullptr;
    if (Type == nullptr)
    {
        return Source;
    }
    const FStructInfo* Struct = Type->Struct;
    for (int32 Index = 1; Index < Parts.Num(); ++Index)
    {
        const FPropertyInfo* const Property = Struct != nullptr ? FReflection::FindProperty(*Struct, Parts[Index]) : nullptr;
        if (Property == nullptr)
        {
            return MakeError("{} has no '{}'.", Parts[Index - 1], Parts[Index]);
        }
        Source.Steps.Add(Property);
        Struct = Property->Struct;
    }
    Source.Type = Type;
    return Source;
}

TResult<void> FWidgetPaths::CheckType(const FWidgetSource& Source, EWidgetBinding Type, FStringView Name)
{
    const EPropertyType Held = Source.Steps.Last()->Type;
    const bool bNumber = Held == EPropertyType::Float || Held == EPropertyType::Int32;
    switch (Type)
    {
    case EWidgetBinding::Text:
        return bNumber || Held == EPropertyType::String || Held == EPropertyType::Bool
            ? TResult<void>()
            : MakeError("{} is neither a text nor a number.", Name);
    case EWidgetBinding::Number:
        return bNumber ? TResult<void>() : MakeError("{} is not a number.", Name);
    case EWidgetBinding::Flag:
        return bNumber || Held == EPropertyType::Bool ? TResult<void>() : MakeError("{} is not true or false.", Name);
    case EWidgetBinding::Color:
        return Held == EPropertyType::Color ? TResult<void>() : MakeError("{} is not a color.", Name);
    case EWidgetBinding::Point:
        break;
    }
    return MakeError("{}: only the game's code gives a point.", Name);
}

void FWidgetPaths::AddValues(TArray<FWidgetPath>& Paths, MWorld& World, FWidgetBindings& Bindings)
{
    for (FWidgetPath& Path : Paths)
    {
        const void* const Value = FindValue(Path.Value, World);
        if (Value == nullptr)
        {
            continue;
        }
        const FString& Name = Path.Binding.Name;
        switch (Path.Binding.Type)
        {
        case EWidgetBinding::Text:
            if (!Bindings.Texts.Contains(Name) && !Bindings.LocalizedTexts.Contains(Name))
            {
                AddText(Path, Value, Bindings);
            }
            break;
        case EWidgetBinding::Number:
        {
            const void* const Whole = Path.Whole.Type != nullptr ? FindValue(Path.Whole, World) : nullptr;
            const float Divisor = Whole != nullptr ? ReadNumber(Path.Whole, Whole) : 1.0f;
            if (!Bindings.Numbers.Contains(Name))
            {
                Bindings.Numbers.Add(Name, Divisor != 0.0f ? ReadNumber(Path.Value, Value) / Divisor : 0.0f);
            }
            break;
        }
        case EWidgetBinding::Flag:
            if (!Bindings.Flags.Contains(Name))
            {
                Bindings.Flags.Add(Name, ReadNumber(Path.Value, Value) > 0.0f);
            }
            break;
        case EWidgetBinding::Color:
            if (!Bindings.Colors.Contains(Name))
            {
                Bindings.Colors.Add(Name, *static_cast<const FColor*>(Value));
            }
            break;
        case EWidgetBinding::Point:
            break;
        }
    }
}

void FWidgetPaths::AddText(const FWidgetPath& Path, const void* Value, FWidgetBindings& Bindings)
{
    const FPropertyInfo& Property = *Path.Value.Steps.Last();
    if (Property.LocalizedCategory.IsEmpty())
    {
        Bindings.Texts.Add(Path.Binding.Name, ReadText(Path.Value, Value));
    }
    else
    {
        Bindings.LocalizedTexts.Add(Path.Binding.Name, FText::FromSource(*static_cast<const FString*>(Value), Property.LocalizedCategory));
    }
}

const void* FWidgetPaths::FindValue(FWidgetSource& Source, MWorld& World)
{
    // The entity of the last frame, or else the first one that has the component
    void* Object = Source.Entity.GetWorld() == &World && Source.Entity.IsValid() ? Source.Type->Find(Source.Entity) : nullptr;
    if (Object == nullptr && Source.Wait > 0)
    {
        --Source.Wait;
        return nullptr;
    }
    if (Object == nullptr)
    {
        World.Each<FNameComponent>([&Object, &Source](MEntity Entity, const FNameComponent&)
        {
            if (Object == nullptr)
            {
                Object = Source.Type->Find(Entity);
                Source.Entity = Entity;
            }
        });
    }
    Source.Wait = Object == nullptr ? WaitAfterMiss : 0;
    for (const FPropertyInfo* const Step : Source.Steps)
    {
        Object = Object != nullptr ? Step->GetAddress(Object) : nullptr;
    }
    return Object;
}

float FWidgetPaths::ReadNumber(const FWidgetSource& Source, const void* Value)
{
    switch (Source.Steps.Last()->Type)
    {
    case EPropertyType::Float: return *static_cast<const float*>(Value);
    case EPropertyType::Int32: return static_cast<float>(*static_cast<const int32*>(Value));
    case EPropertyType::Bool:  return *static_cast<const bool*>(Value) ? 1.0f : 0.0f;
    default:                   return 0.0f;
    }
}

FString FWidgetPaths::ReadText(const FWidgetSource& Source, const void* Value)
{
    switch (Source.Steps.Last()->Type)
    {
    case EPropertyType::Int32:  return FString::Format("{}", *static_cast<const int32*>(Value));
    case EPropertyType::Float:  return FString::Format("{:.0f}", *static_cast<const float*>(Value));
    case EPropertyType::Bool:   return *static_cast<const bool*>(Value) ? FString("Yes") : FString("No");
    case EPropertyType::String: return *static_cast<const FString*>(Value);
    default:                    return {};
    }
}
