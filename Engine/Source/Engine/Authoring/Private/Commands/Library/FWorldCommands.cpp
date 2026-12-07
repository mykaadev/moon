#include "Commands/Library/FWorldCommands.h"

#include "Commands/Library/MWorldCommandRunner.h"
#include "Components/MComponentRegistry.h"

/** The id of every command the world registers */
static constexpr FStringView CommandIds[] = {"entity.create", "entity.rename", "entity.delete", "entity.duplicate",
    "entity.move", "entity.setActive", "entity.list", "entity.show", "entity.references", "edit.copy", "edit.paste",
    "folder.rename", "component.add", "component.remove", "property.set", "property.reset", "mesh.addparts"};

void FWorldCommands::Register(MCommands& Commands, const FWorldCommandContext& Context)
{
    ENGINE_CHECKF(Context.Types != nullptr, "The world's commands need the component types.");
    const TSharedPtr<MWorldCommandRunner> Runner = MakeShared<MWorldCommandRunner>(Commands, Context);
    MWorldCommandRunner::RegisterEntityCommands(Commands, Runner);
    MWorldCommandRunner::RegisterClipboardCommands(Commands, Runner);
    MWorldCommandRunner::RegisterComponentCommands(Commands, Runner);
}

void FWorldCommands::Unregister(MCommands& Commands)
{
    for (const FStringView Id : CommandIds)
    {
        Commands.Unregister(Id);
    }
}

TResult<MEntity> FWorldCommands::FindEntity(MWorld& World, FStringView Reference)
{
    if (Reference.StartsWith("#"))
    {
        const TOptional<int64> Number = FString(Reference.Mid(1)).ToInt64();
        const MEntity Entity = Number.IsSet() && Number.GetValue() >= 0 && Number.GetValue() <= UINT32_MAX
            ? World.GetEntity(static_cast<uint32>(Number.GetValue()))
            : MEntity();
        if (!Entity.IsValid())
        {
            return MakeError("No entity has the number {}.", Reference);
        }
        return Entity;
    }
    const MEntity Entity = World.Find(Reference);
    if (!Entity.IsValid())
    {
        return MakeError("No entity is named '{}'.", Reference);
    }
    return Entity;
}

FString FWorldCommands::GetReference(MEntity Entity)
{
    if (!Entity.IsValid())
    {
        return FString();
    }
    return Entity.GetWorld()->Find(Entity.GetName()) == Entity ? FString(Entity.GetName())
                                                               : FString::Format("#{}", Entity.GetNumber());
}

TResult<FPropertyTarget> FWorldCommands::FindProperty(const MComponentRegistry& Types, MEntity Entity, FStringView Path)
{
    const TArray<FString> Names = FString(Path).Split(".");
    if (Names.Num() < 2)
    {
        return MakeError("'{}' must name a component and a property, such as Sprite.Tint.", Path);
    }
    const TOptional<FComponentPart> Part = Types.FindPart(Entity, Names[0]);
    if (!Part.IsSet())
    {
        return Types.FindPartType(Names[0]) == nullptr
            ? MakeError("No registered component is named '{}'.", Names[0])
            : MakeError("'{}' has no {} component.", Entity.GetName(), Names[0]);
    }

    // Each name after the component is a property, with an element's index in brackets for a list; all but the last
    // hold structs
    FPropertyTarget Target{.Component = Part->Type, .Owner = Part->Type->Struct, .Object = Part->Object};
    for (int32 Index = 1; Index < Names.Num(); ++Index)
    {
        FStringView Name = Names[Index].View();
        TOptional<int32> Element;
        if (const int32 Bracket = Name.FindChar('['); Bracket != IndexNone && Name.EndsWith("]"))
        {
            const TOptional<int64> Number = Name.Mid(Bracket + 1, Name.Len() - Bracket - 2).ToInt64();
            if (!Number.IsSet() || Number.GetValue() < 0)
            {
                return MakeError("'{}' must give an element's number in brackets, such as Meshes[0].", Name);
            }
            Element = static_cast<int32>(Number.GetValue());
            Name = Name.Left(Bracket);
        }
        Target.Property = nullptr;
        for (const FPropertyInfo& Property : Target.Owner->Properties)
        {
            Target.Property = Property.Name == Name ? &Property : Target.Property;
        }
        if (Target.Property == nullptr)
        {
            return MakeError("{} has no property named '{}'.", Target.Owner->DisplayName, Name);
        }
        if (Element.IsSet())
        {
            if (const TResult<void> Entered = EnterElement(Target, Name, Element.GetValue()); Entered.IsError())
            {
                return Entered.GetError();
            }
        }
        if (Index + 1 < Names.Num())
        {
            if (Target.Property->Kind != EPropertyKind::Struct)
            {
                return MakeError("{} holds no properties of its own.", Name);
            }
            Target.Object = Target.Property->GetAddress(Target.Object);
            Target.Owner = Target.Property->Struct;
        }
    }
    return Target;
}

TResult<void> FWorldCommands::EnterElement(FPropertyTarget& Target, FStringView Name, int32 Element)
{
    const FListInfo* const List = Target.Property->List;
    void* const Value = Target.Property->GetAddress(Target.Object);
    if (List == nullptr)
    {
        return MakeError("{} is not a list, so it has no elements.", Name);
    }
    if (Element >= List->GetNum(Value))
    {
        return MakeError("{} has {} elements, so it has no element {}.", Name, List->GetNum(Value), Element);
    }
    Target.Property = &List->Element;
    Target.Object = List->GetElement(Value, Element);
    Target.Owner = nullptr;
    return {};
}

FString FWorldCommands::MakeUniqueName(MWorld& World, FStringView Base)
{
    if (!World.Find(Base).IsValid())
    {
        return FString(Base);
    }

    // A number at the end of the name counts on from there
    int32 Digits = 0;
    while (Digits < Base.Len() && FChar::IsDigit(Base[Base.Len() - 1 - Digits]))
    {
        ++Digits;
    }
    FStringView Stem = Base;
    int32 Number = 2;
    if (Digits > 0 && Digits < Base.Len() && Base[Base.Len() - 1 - Digits] == ' ')
    {
        Number = static_cast<int32>(Base.Right(Digits).ToInt64().Get(1)) + 1;
        Stem = Base.Left(Base.Len() - Digits - 1);
    }
    for (;; ++Number)
    {
        const FString Name = FString::Format("{} {}", Stem, Number);
        if (!World.Find(Name).IsValid())
        {
            return Name;
        }
    }
}

bool FWorldCommands::IsWithinLimits(const FPropertyInfo& Property, const void* Value)
{
    const float Min = Property.ClampMin.Get(-3.0e38f);
    const float Max = Property.ClampMax.Get(3.0e38f);
    const auto IsWithin = [Min, Max](const float* Values, int32 Count)
    {
        for (int32 Index = 0; Index < Count; ++Index)
        {
            if (!(Values[Index] >= Min && Values[Index] <= Max))
            {
                return false;
            }
        }
        return true;
    };
    switch (Property.Kind)
    {
    case EPropertyKind::Int32:
    {
        const float Number = static_cast<float>(*static_cast<const int32*>(Value));
        return IsWithin(&Number, 1);
    }
    case EPropertyKind::Float:   return IsWithin(static_cast<const float*>(Value), 1);
    case EPropertyKind::Vector2: return IsWithin(&static_cast<const FVector2*>(Value)->X, 2);
    case EPropertyKind::Vector:  return IsWithin(&static_cast<const FVector*>(Value)->X, 3);
    default:                     return true;
    }
}
