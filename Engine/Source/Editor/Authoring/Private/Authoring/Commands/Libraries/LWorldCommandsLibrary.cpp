#include "Authoring/Commands/Libraries/LWorldCommandsLibrary.h"

#include "Authoring/Commands/Objects/MFreeNames.h"
#include "Authoring/Commands/Objects/MWorldCommandRunner.h"
#include "Authoring/Commands/Types/FNumberedName.h"
#include "Core/Reflection/Libraries/LPropertyPathsLibrary.h"
#include "Core/Reflection/Libraries/LPropertyTextLibrary.h"
#include "Core/Reflection/Types/FAnyValue.h"
#include "World/Components/CNameComponent.h"
#include "World/Components/CPrefabLinkComponent.h"
#include "World/Prefabs/Subsystems/SPrefabLibrarySubsystem.h"
#include "World/Registries/MComponentRegistry.h"

void LWorldCommandsLibrary::Register(MCommandRegistry& Commands, const FAuthoringCommandContext& Context)
{
    ENGINE_CHECKF(Context.Types != nullptr, "The world's commands need the component types.");
    const TSharedPtr<MWorldCommandRunner> Runner = MakeShared<MWorldCommandRunner>(Commands, Context);
    MWorldCommandRunner::RegisterEntityCommands(Commands, Runner);
    MWorldCommandRunner::RegisterComponentCommands(Commands, Runner);
    MWorldCommandRunner::RegisterGroupCommands(Commands, Runner);
    MWorldCommandRunner::RegisterValueCommands(Commands, Runner);
}

FString LWorldCommandsLibrary::GetCopiedComponent(FStringView Text)
{
    if (!Text.StartsWith(ValuesHeader))
    {
        return FString();
    }
    const FStringView Rest = Text.Mid(ValuesHeader.Len());
    const int32 End = Rest.Find("\n");
    return FString(End == IndexNone ? Rest : Rest.Left(End)).TrimStartAndEnd();
}

TResult<FEntity> LWorldCommandsLibrary::FindEntity(MWorld& World, FStringView Reference)
{
    return ReadReference(World, Reference, Reference.StartsWith("#") ? FEntity() : World.FindEntity(Reference));
}

TArray<TResult<FEntity>> LWorldCommandsLibrary::FindEntities(MWorld& World, TArrayView<const FStringView> References)
{
    const TMap<FStringView, FEntity> Firsts = FindFirsts(World, References);
    TArray<TResult<FEntity>> Entities;
    Entities.Reserve(References.Num());
    for (const FStringView Reference : References)
    {
        Entities.Add(ReadReference(World, Reference, Firsts.FindChecked(Reference)));
    }
    return Entities;
}

TResult<FEntity> LWorldCommandsLibrary::ReadReference(MWorld& World, FStringView Reference, FEntity First)
{
    if (Reference.StartsWith("#"))
    {
        const TOptional<int64> Number = Reference.Mid(1).ToInt64();
        const FEntity Entity = Number.IsSet() && Number.GetValue() >= 0 && Number.GetValue() <= UINT32_MAX
            ? World.GetEntity(static_cast<uint32>(Number.GetValue()))
            : FEntity();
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
    const FEntity Entity = Id.IsSet() ? World.FindById(Id.GetValue()) : FEntity();
    if (!Entity.IsValid())
    {
        return Id.IsSet() ? MakeError("No entity has the id {}.", Reference) : MakeError("No entity is named '{}'.", Reference);
    }
    return Entity;
}

FEntity LWorldCommandsLibrary::GetResultEntity(MWorld& World, const FCommandResult& Result)
{
    return Result.Entity.IsSet() ? World.GetEntity(Result.Entity.GetValue()) : FEntity();
}

FString LWorldCommandsLibrary::GetReference(FEntity Entity)
{
    return Entity.IsValid() ? MakeReference(Entity, Entity.GetWorld()->FindEntity(Entity.GetName())) : FString();
}

TArray<FString> LWorldCommandsLibrary::GetReferences(TArrayView<const FEntity> Entities)
{
    TArray<FStringView> Names;
    Names.Reserve(Entities.Num());
    MWorld* World = nullptr;
    for (const FEntity Entity : Entities)
    {
        if (Entity.IsValid())
        {
            Names.Add(Entity.GetName());
            World = Entity.GetWorld();
        }
    }
    const TMap<FStringView, FEntity> Firsts = World != nullptr ? FindFirsts(*World, Names) : TMap<FStringView, FEntity>();
    TArray<FString> References;
    References.Reserve(Entities.Num());
    for (const FEntity Entity : Entities)
    {
        References.Add(Entity.IsValid() ? MakeReference(Entity, Firsts.FindChecked(Entity.GetName())) : FString());
    }
    return References;
}

TMap<FStringView, FEntity> LWorldCommandsLibrary::FindFirsts(MWorld& World, TArrayView<const FStringView> Names)
{
    TMap<FStringView, FEntity> Firsts;
    for (const FStringView Name : Names)
    {
        Firsts.Add(Name, FEntity());
    }
    World.Each<CNameComponent>([&Firsts](FEntity Entity, const CNameComponent& Name)
    {
        FEntity* const First = Firsts.Find(Name.Name);
        if (First != nullptr && !First->IsValid())
        {
            *First = Entity;
        }
    });
    return Firsts;
}

FString LWorldCommandsLibrary::MakeReference(FEntity Entity, FEntity First)
{
    // A name that reads as a number or as a list, or that loses its outer spaces, leads elsewhere
    const FStringView Name = Entity.GetName();
    const bool bPlain = !Name.StartsWith("#") && !Name.Contains(",") && Name == Name.TrimStartAndEnd();
    return bPlain && First == Entity ? FString(Name) : FString::Format("#{}", Entity.GetNumber());
}

TResult<void> LWorldCommandsLibrary::CheckName(FStringView Name)
{
    return Name.TrimStartAndEnd().IsEmpty() ? MakeError("An entity needs a name.") : TResult<void>();
}

FString LWorldCommandsLibrary::MakeUniqueName(MWorld& World, FStringView Base)
{
    return World.FindEntity(Base).IsValid() ? MFreeNames(World).Take(Base) : FString(Base);
}

FString LWorldCommandsLibrary::FindFreeName(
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

void LWorldCommandsLibrary::GiveFreeName(FEntity Entity)
{
    MFreeNames(*Entity.GetWorld()).Rename(Entity);
}

TResult<void> LWorldCommandsLibrary::CheckLimits(const FPropertyInfo& Property, const void* Value, FStringView Path)
{
    const float Min = Property.ClampMin.Get(-LMathLibrary::MaxFloat);
    const float Max = Property.ClampMax.Get(LMathLibrary::MaxFloat);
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

TResult<FEntity> LWorldCommandsLibrary::GetEntity(
    MWorld& World, const FCommandArguments& Arguments, const TFunction<FEntity()>& GetSelection, FStringView Input)
{
    if (const FString* const Reference = Arguments.FindArgument(Input))
    {
        return FindEntity(World, *Reference);
    }
    const FEntity Selected = GetSelection ? GetSelection() : FEntity();
    if (!Selected.IsValid() || Selected.GetWorld() != &World)
    {
        return MakeError("Nothing is selected; name the entity with --{}.", Input);
    }
    return Selected;
}

TResult<FEntity> LWorldCommandsLibrary::GetOptionalEntity(MWorld& World, const FCommandArguments& Arguments, FStringView Input)
{
    const FString* const Reference = Arguments.FindArgument(Input);
    return Reference != nullptr ? FindEntity(World, *Reference) : TResult<FEntity>(FEntity());
}

TResult<FVector> LWorldCommandsLibrary::ReadLocation(
    const FCommandArguments& Arguments, const TFunction<FVector()>& GetNewLocation)
{
    FVector Location = GetNewLocation ? GetNewLocation() : FVector::Zero();
    if (const FString* const Text = Arguments.FindArgument("location"))
    {
        FPropertyInfo LocationProperty;
        LocationProperty.Name = "location";
        LocationProperty.Type = EPropertyType::Vector;
        ENGINE_RETURN_IF_ERROR(LPropertyTextLibrary::ReadValue(LocationProperty, &Location, *Text));
    }
    return Location;
}

int32 LWorldCommandsLibrary::RecordCreated(MTransactions& Transactions, FEntity Made, SPrefabLibrarySubsystem* Prefabs)
{
    TArray<FEntity> Members = {Made};
    if (Made.HasComponent<CPrefabLinkComponent>())
    {
        Members = Prefabs != nullptr ? Prefabs->FindInstanceEntities(Made) : SPrefabLibrarySubsystem::GetInstanceEntities(Made);
    }
    for (const FEntity Member : Members)
    {
        Transactions.Created(Member);
    }
    return Members.Num();
}

void LWorldCommandsLibrary::Select(const TFunction<void(FEntity)>& OnSelect, FEntity Entity)
{
    if (OnSelect)
    {
        OnSelect(Entity);
    }
}

void LWorldCommandsLibrary::AddHierarchy(FEntity Root, TArray<FEntity>& List)
{
    if (List.Contains(Root))
    {
        return;
    }
    List.Add(Root);
    for (const FEntity Child : Root.GetChildren())
    {
        if (Child.GetId().IsValid())
        {
            AddHierarchy(Child, List);
        }
    }
}

FCommandInput LWorldCommandsLibrary::GetEntityInput()
{
    return FCommandInput::MakeOptional(
        "entity", "entity", "The entity: its name, # and its number, or its id. Without it, the selection");
}

FCommandInput LWorldCommandsLibrary::GetEntitiesInput()
{
    return FCommandInput::MakeOptional(
        "entities", "entities", "The entities, separated by commas. Without it, the selection");
}
