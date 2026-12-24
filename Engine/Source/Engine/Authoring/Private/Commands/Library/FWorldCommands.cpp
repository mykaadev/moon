#include "Commands/Library/FWorldCommands.h"

#include "Commands/Data/FNumberedName.h"
#include "Commands/MFreeNames.h"
#include "Commands/MWorldCommandRunner.h"
#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Reflection/FAnyValue.h"
#include "Reflection/Library/FPropertyText.h"

void FWorldCommands::Register(MCommands& Commands, const FAuthoringCommandContext& Context)
{
    ENGINE_CHECKF(Context.Types != nullptr, "The world's commands need the component types.");
    const TSharedPtr<MWorldCommandRunner> Runner = MakeShared<MWorldCommandRunner>(Commands, Context);
    MWorldCommandRunner::RegisterEntityCommands(Commands, Runner);
    MWorldCommandRunner::RegisterComponentCommands(Commands, Runner);
    MWorldCommandRunner::RegisterGroupCommands(Commands, Runner);
    MWorldCommandRunner::RegisterValueCommands(Commands, Runner);
}

FString FWorldCommands::GetCopiedComponent(FStringView Text)
{
    if (!Text.StartsWith(ValuesHeader))
    {
        return FString();
    }
    const FStringView Rest = Text.Mid(ValuesHeader.Len());
    const int32 End = Rest.Find("\n");
    return FString(End == IndexNone ? Rest : Rest.Left(End)).TrimStartAndEnd();
}

TResult<MEntity> FWorldCommands::FindEntity(MWorld& World, FStringView Reference)
{
    return ReadReference(World, Reference, Reference.StartsWith("#") ? MEntity() : World.FindEntity(Reference));
}

TArray<TResult<MEntity>> FWorldCommands::FindEntities(MWorld& World, TArrayView<const FStringView> References)
{
    const TMap<FStringView, MEntity> Firsts = FindFirsts(World, References);
    TArray<TResult<MEntity>> Entities;
    Entities.Reserve(References.Num());
    for (const FStringView Reference : References)
    {
        Entities.Add(ReadReference(World, Reference, Firsts.FindChecked(Reference)));
    }
    return Entities;
}

TResult<MEntity> FWorldCommands::ReadReference(MWorld& World, FStringView Reference, MEntity First)
{
    if (Reference.StartsWith("#"))
    {
        const TOptional<int64> Number = Reference.Mid(1).ToInt64();
        const MEntity Entity = Number.IsSet() && Number.GetValue() >= 0 && Number.GetValue() <= UINT32_MAX
            ? World.GetEntity(static_cast<uint32>(Number.GetValue()))
            : MEntity();
        if (!Entity.IsValid())
        {
            return MakeError("No entity has the number {}.", Reference);
        }
        return Entity;
    }
    if (First.IsValid())
    {
        return First;
    }
    const TOptional<FEntityId> Id = FEntityId::Parse(Reference);
    const MEntity Entity = Id.IsSet() ? World.FindById(Id.GetValue()) : MEntity();
    if (!Entity.IsValid())
    {
        return Id.IsSet() ? MakeError("No entity has the id {}.", Reference) : MakeError("No entity is named '{}'.", Reference);
    }
    return Entity;
}

MEntity FWorldCommands::GetResultEntity(MWorld& World, const FCommandResult& Result)
{
    return Result.Entity.IsSet() ? World.GetEntity(Result.Entity.GetValue()) : MEntity();
}

FString FWorldCommands::GetReference(MEntity Entity)
{
    return Entity.IsValid() ? MakeReference(Entity, Entity.GetWorld()->FindEntity(Entity.GetName())) : FString();
}

TArray<FString> FWorldCommands::GetReferences(TArrayView<const MEntity> Entities)
{
    TArray<FStringView> Names;
    Names.Reserve(Entities.Num());
    MWorld* World = nullptr;
    for (const MEntity Entity : Entities)
    {
        if (Entity.IsValid())
        {
            Names.Add(Entity.GetName());
            World = Entity.GetWorld();
        }
    }
    const TMap<FStringView, MEntity> Firsts = World != nullptr ? FindFirsts(*World, Names) : TMap<FStringView, MEntity>();
    TArray<FString> References;
    References.Reserve(Entities.Num());
    for (const MEntity Entity : Entities)
    {
        References.Add(Entity.IsValid() ? MakeReference(Entity, Firsts.FindChecked(Entity.GetName())) : FString());
    }
    return References;
}

TMap<FStringView, MEntity> FWorldCommands::FindFirsts(MWorld& World, TArrayView<const FStringView> Names)
{
    TMap<FStringView, MEntity> Firsts;
    for (const FStringView Name : Names)
    {
        Firsts.Add(Name, MEntity());
    }
    World.Each<FNameComponent>([&Firsts](MEntity Entity, const FNameComponent& Name)
    {
        MEntity* const First = Firsts.Find(Name.Name);
        if (First != nullptr && !First->IsValid())
        {
            *First = Entity;
        }
    });
    return Firsts;
}

FString FWorldCommands::MakeReference(MEntity Entity, MEntity First)
{
    // A name that reads as a number or as a list, or that loses its outer spaces, leads elsewhere
    const FStringView Name = Entity.GetName();
    const bool bPlain = !Name.StartsWith("#") && !Name.Contains(",") && Name == Name.TrimStartAndEnd();
    return bPlain && First == Entity ? FString(Name) : FString::Format("#{}", Entity.GetNumber());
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

    TResult<FPropertyTarget> Target = FindProperty(*Part->Type->Struct, Part->Object, Path.RightChop(Names[0].Len() + 1));
    if (Target.IsOk())
    {
        Target->Component = Part->Type;
    }
    return Target;
}

TResult<FPropertyTarget> FWorldCommands::FindProperty(const FStructInfo& Struct, void* Object, FStringView Path)
{
    // Each name is a property, with a bracketed index for lists
    const TArray<FString> Names = FString(Path).Split(".");
    FPropertyTarget Target;
    Target.Owner = &Struct;
    Target.Object = Object;
    for (int32 Index = 0; Index < Names.Num(); ++Index)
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
        Target.Property = FReflection::FindProperty(*Target.Owner, Name);
        if (Target.Property == nullptr)
        {
            return MakeError("{} has no property named '{}'.", Target.Owner->DisplayName, Name);
        }
        if (Element.IsSet())
        {
            ENGINE_RETURN_IF_ERROR(EnterElement(Target, Name, Element.GetValue()));
        }
        if (Index + 1 < Names.Num())
        {
            ENGINE_RETURN_IF_ERROR(EnterProperty(Target, Name));
        }
    }
    return Target;
}

TResult<void> FWorldCommands::EnterProperty(FPropertyTarget& Target, FStringView Name)
{
    void* const Value = Target.Property->GetAddress(Target.Object);
    if (Target.Property->Type == EPropertyType::Struct)
    {
        Target.Object = Value;
        Target.Owner = Target.Property->Struct;
        return {};
    }
    if (Target.Property->Type != EPropertyType::AnyOf)
    {
        return MakeError("{} holds no properties of its own.", Name);
    }
    FAnyValue& Any = *static_cast<FAnyValue*>(Value);
    if (!Any.IsSet())
    {
        return MakeError("{} holds nothing. Give it a type first, such as {{ Type = \"Name\" }}.", Name);
    }
    Target.Object = Any.GetAddress();
    Target.Owner = Any.GetStruct();
    return {};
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

TResult<void> FWorldCommands::CheckName(FStringView Name)
{
    return Name.TrimStartAndEnd().IsEmpty() ? MakeError("An entity needs a name.") : TResult<void>();
}

FString FWorldCommands::MakeUniqueName(MWorld& World, FStringView Base)
{
    return World.FindEntity(Base).IsValid() ? MFreeNames(World).Take(Base) : FString(Base);
}

FString FWorldCommands::FindFreeName(
    FStringView Base, char Separator, const TFunction<bool(FStringView)>& IsTaken)
{
    if (!IsTaken(Base))
    {
        return FString(Base);
    }

    // A number at the end of the name counts on from there
    const FNumberedName Parts(Base, Separator);
    for (int32 Number = Parts.Number + 1;; ++Number)
    {
        const FString Name = FString::Format("{}{}{}", Parts.Stem, Separator, Number);
        if (!IsTaken(Name))
        {
            return Name;
        }
    }
}

void FWorldCommands::GiveFreeName(MEntity Entity)
{
    MFreeNames(*Entity.GetWorld()).Rename(Entity);
}

TResult<void> FWorldCommands::CheckLimits(const FPropertyInfo& Property, const void* Value, FStringView Path)
{
    const float Min = Property.ClampMin.Get(-FMath::MaxFloat);
    const float Max = Property.ClampMax.Get(FMath::MaxFloat);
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
    bool bWithin = true;
    switch (Property.Type)
    {
    case EPropertyType::Int32:
    {
        const float Number = static_cast<float>(*static_cast<const int32*>(Value));
        bWithin = IsWithin(&Number, 1);
        break;
    }
    case EPropertyType::Float:   bWithin = IsWithin(static_cast<const float*>(Value), 1); break;
    case EPropertyType::Vector2: bWithin = IsWithin(&static_cast<const FVector2*>(Value)->X, 2); break;
    case EPropertyType::Vector:  bWithin = IsWithin(&static_cast<const FVector*>(Value)->X, 3); break;
    default:                     break;
    }
    if (bWithin)
    {
        return {};
    }
    if (Property.ClampMin.IsSet() && Property.ClampMax.IsSet())
    {
        return MakeError(
            "{} must be within {} and {}.", Path, Property.ClampMin.GetValue(), Property.ClampMax.GetValue());
    }
    if (Property.ClampMin.IsSet())
    {
        return MakeError("{} must be at least {}.", Path, Property.ClampMin.GetValue());
    }
    if (Property.ClampMax.IsSet())
    {
        return MakeError("{} must be at most {}.", Path, Property.ClampMax.GetValue());
    }
    return MakeError("{} must be a number.", Path);
}

TResult<MEntity> FWorldCommands::GetEntity(
    MWorld& World, const MCommandArguments& Arguments, const TFunction<MEntity()>& GetSelection, FStringView Input)
{
    if (const FString* const Reference = Arguments.FindArgument(Input))
    {
        return FindEntity(World, *Reference);
    }
    const MEntity Selected = GetSelection ? GetSelection() : MEntity();
    if (!Selected.IsValid() || Selected.GetWorld() != &World)
    {
        return MakeError("Nothing is selected; name the entity with --{}.", Input);
    }
    return Selected;
}

TResult<MEntity> FWorldCommands::GetOptionalEntity(MWorld& World, const MCommandArguments& Arguments, FStringView Input)
{
    const FString* const Reference = Arguments.FindArgument(Input);
    return Reference != nullptr ? FindEntity(World, *Reference) : TResult<MEntity>(MEntity());
}

TResult<FVector> FWorldCommands::ReadLocation(
    const MCommandArguments& Arguments, const TFunction<FVector()>& GetNewLocation)
{
    FVector Location = GetNewLocation ? GetNewLocation() : FVector::Zero();
    if (const FString* const Text = Arguments.FindArgument("location"))
    {
        FPropertyInfo LocationProperty;
        LocationProperty.Name = "location";
        LocationProperty.Type = EPropertyType::Vector;
        ENGINE_RETURN_IF_ERROR(FPropertyText::ReadValue(LocationProperty, &Location, *Text));
    }
    return Location;
}

int32 FWorldCommands::RecordCreated(MTransactions& Transactions, MEntity Made, MPrefabLibrary* Prefabs)
{
    TArray<MEntity> Members = {Made};
    if (Made.HasComponent<FPrefabLinkComponent>())
    {
        Members = Prefabs != nullptr ? Prefabs->FindInstanceEntities(Made) : MPrefabLibrary::GetInstanceEntities(Made);
    }
    for (const MEntity Member : Members)
    {
        Transactions.Created(Member);
    }
    return Members.Num();
}

void FWorldCommands::Select(const TFunction<void(MEntity)>& OnSelect, MEntity Entity)
{
    if (OnSelect)
    {
        OnSelect(Entity);
    }
}

void FWorldCommands::AddHierarchy(MEntity Root, TArray<MEntity>& List)
{
    if (List.Contains(Root))
    {
        return;
    }
    List.Add(Root);
    for (const MEntity Child : Root.GetChildren())
    {
        if (Child.GetId().IsValid())
        {
            AddHierarchy(Child, List);
        }
    }
}

FCommandInput FWorldCommands::GetEntityInput()
{
    return FCommandInput::MakeOptional(
        "entity", "entity", "The entity: its name, # and its number, or its id. Without it, the selection");
}

FCommandInput FWorldCommands::GetEntitiesInput()
{
    return FCommandInput::MakeOptional(
        "entities", "entities", "The entities, separated by commas. Without it, the selection");
}
