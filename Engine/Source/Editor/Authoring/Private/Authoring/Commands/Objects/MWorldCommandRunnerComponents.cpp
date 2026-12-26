#include "Authoring/Commands/Objects/MWorldCommandRunner.h"

#include "Assets/Meshes/Libraries/LMeshesLibrary.h"
#include "Assets/Objects/MAssetLoader.h"
#include "Authoring/Commands/Libraries/LAuthoringCommandsLibrary.h"
#include "Authoring/Commands/Libraries/LPropertyCommandsLibrary.h"
#include "Core/Reflection/Libraries/LPropertyTextLibrary.h"
#include "World/Components/CNameComponent.h"
#include "World/Components/CPrefabLinkComponent.h"
#include "World/Components/CStaticMeshComponent.h"
#include "World/Libraries/LEntityPropertiesLibrary.h"
#include "World/Prefabs/Subsystems/SPrefabLibrarySubsystem.h"
#include "World/Registries/MComponentRegistry.h"

TResult<FCommandResult> MWorldCommandRunner::AddParts(const FCommandArguments& Arguments)
{
    const TResult<FEntity> Found = GetEntity(Arguments);
    ENGINE_RETURN_IF_ERROR(Found);
    const FEntity Owner = *Found;
    const CStaticMeshComponent* const Body = Owner.FindComponent<CStaticMeshComponent>();
    if (Body == nullptr || !Body->Mesh.IsValid())
    {
        return MakeError("'{}' has no mesh to take parts from.", Owner.GetName());
    }
    if (!Body->Part.IsEmpty())
    {
        return MakeError(
            "'{}' draws the part '{}'; run it on the entity that draws the mesh's body.", Owner.GetName(), Body->Part);
    }
    if (Context.Meshes == nullptr)
    {
        return MakeError("This tool cannot read meshes.");
    }
    // A copy, since adding components may move the stored one
    const CStaticMeshComponent Template = *Body;
    const TResult<TSharedPtr<const FMeshData>> Loaded = Context.Meshes->LoadMeshData(Template.Mesh);
    ENGINE_RETURN_IF_ERROR(Loaded);
    const FMeshData& Data = **Loaded;
    if (Data.Parts.IsEmpty())
    {
        return MakeError(
            "The mesh of '{}' has no parts: its moving pieces need nodes named PART_ in the art.", Owner.GetName());
    }
    const int32 Added = AddPartEntities(Owner, Template, Data);
    GetWorld().RefreshTransforms();
    LWorldCommandsLibrary::Select(Context.Select, Owner);
    const FString Message = Added == 0
        ? FString::Format("'{}' has an entity for each of its {} parts already.", Owner.GetName(), Data.Parts.Num())
        : FString::Format("Added {} part entities under '{}'.", Added, Owner.GetName());
    return FCommandResult(Message, Owner.GetNumber());
}

int32 MWorldCommandRunner::AddPartEntities(
    FEntity Owner, const CStaticMeshComponent& Template, const FMeshData& Data) const
{
    // Parents come first, so the entity of the part each hangs from is made before it
    const TArray<FString> Names = LMeshesLibrary::GetPartNames(Data);
    TArray<FEntity> PartEntities;
    PartEntities.SetNum(Data.Parts.Num());
    int32 Added = 0;
    for (int32 Index = 0; Index < Data.Parts.Num(); ++Index)
    {
        const int32 ParentPart = Data.Parts[Index].Parent;
        const FEntity Parent = PartEntities.IsValidIndex(ParentPart) ? PartEntities[ParentPart] : Owner;
        PartEntities[Index] = Parent.FindPartChild(Names[Index]);
        if (PartEntities[Index].IsValid())
        {
            continue;
        }
        const FTransform Rest = LMeshesLibrary::GetNodeTransform(Data, Data.Parts[Index].Node);
        const FTransform Local = Data.Parts.IsValidIndex(ParentPart)
            ? Rest.GetRelativeTo(LMeshesLibrary::GetNodeTransform(Data, Data.Parts[ParentPart].Node))
            : Rest;
        const FEntity Entity = MakeEntity(LMeshesLibrary::GetPartDisplayName(Names[Index]), Local, Parent);
        CStaticMeshComponent Piece = Template;
        Piece.Part = Names[Index];
        Entity.AddComponent<CStaticMeshComponent>(MoveTemp(Piece));
        PartEntities[Index] = Entity;
        ++Added;
    }
    return Added;
}

TResult<FCommandResult> MWorldCommandRunner::AddOrRemove(const FCommandArguments& Arguments, bool bAdd)
{
    const TResult<FEntity> Entity = GetEntity(Arguments);
    ENGINE_RETURN_IF_ERROR(Entity);
    // A behavior can be added again; a part is removed by its key, such as Spinner-2
    const FString& Name = Arguments.GetArgument("component");
    const TOptional<FComponentPart> Part = Context.Types->FindPart(*Entity, Name);
    const FComponentType* const Type = Part.IsSet() ? Part->Type : Context.Types->FindPartType(Name);
    ENGINE_RETURN_IF_ERROR(CheckComponentChange(*Entity, Name, Part, Type, bAdd));
    GetTransactions().Modify(*Entity);
    if (bAdd)
    {
        Type->Add(*Entity);
    }
    else
    {
        MComponentRegistry::RemovePart(*Entity, *Part);
    }
    GetWorld().RefreshTransforms();
    const FString Message = bAdd
        ? FString::Format("Added {} to '{}'.", Type->Struct->DisplayName, Entity->GetName())
        : FString::Format("Removed {} from '{}'.", MComponentRegistry::GetDisplayName(*Part), Entity->GetName());
    return FCommandResult(Message, Entity->GetNumber());
}

TResult<void> MWorldCommandRunner::CheckComponentChange(FEntity Entity, FStringView Name,
    const TOptional<FComponentPart>& Part, const FComponentType* Type, bool bAdd) const
{
    if (Type == nullptr)
    {
        return MakeError("No registered component is named '{}'.", Name);
    }
    if (bAdd && Part.IsSet() && !Type->bBehavior)
    {
        return MakeError("'{}' has a {} component already.", Entity.GetName(), Type->Struct->DisplayName);
    }
    if (!bAdd && !Part.IsSet())
    {
        return MakeError("'{}' has no {} component.", Entity.GetName(), Name);
    }
    if (!bAdd && Type->Struct == &LReflectionLibrary::GetStruct<CNameComponent>())
    {
        return MakeError("Every entity keeps its name; rename it instead.");
    }
    if (Type->bSceneSettings)
    {
        return MakeError("{} belongs to the scene: change it in Details with nothing selected (World Settings).", Type->Struct->DisplayName);
    }

    // An instance keeps the components its prefab gives it, so the prefab's changes still reach them
    if (!bAdd && IsFromPrefab(Entity, Part->Key))
    {
        return MakeError("{} comes from the prefab of '{}': remove it in the prefab, or unpack the instance first with "
                         "prefab.unpack.",
            MComponentRegistry::GetDisplayName(*Part), Entity.GetName());
    }
    return {};
}

bool MWorldCommandRunner::IsFromPrefab(FEntity Entity, FStringView Key) const
{
    const CPrefabLinkComponent* const Link = Entity.FindComponent<CPrefabLinkComponent>();
    if (Link == nullptr || Context.Prefabs == nullptr)
    {
        return false;
    }
    const FEntity Base = Context.Prefabs->FindPath(Link->Prefab, Link->Path);
    return Base.IsValid() && Context.Types->FindPart(Base, Key).IsSet();
}

TResult<FPropertyTarget> MWorldCommandRunner::FindEditable(FEntity Entity, FStringView Path) const
{
    const TResult<FPropertyTarget> Target = LEntityPropertiesLibrary::Find(*Context.Types, Entity, Path);
    ENGINE_RETURN_IF_ERROR(Target);
    if (!Target->Property->bEditable)
    {
        return MakeError("{} cannot be edited.", Path);
    }
    return Target;
}

TResult<FCommandResult> MWorldCommandRunner::GetProperty(const FCommandArguments& Arguments)
{
    const TResult<FEntity> Entity = GetShownEntity(Arguments);
    ENGINE_RETURN_IF_ERROR(Entity);
    const FString& Path = Arguments.GetArgument("path");
    FCommandResult Result(FString(), Entity->GetNumber());
    if (!Path.Contains("."))
    {
        const TOptional<FComponentPart> Part = Context.Types->FindPart(*Entity, Path);
        if (!Part.IsSet())
        {
            return MakeError("'{}' has no {} component.", Entity->GetName(), Path);
        }
        Result.Table = LPropertyCommandsLibrary::List(*Part->Type->Struct, Part->Object);
        return Result;
    }
    const TResult<FPropertyTarget> Target = LEntityPropertiesLibrary::Find(*Context.Types, *Entity, Path);
    ENGINE_RETURN_IF_ERROR(Target);
    if (Target->Property->Type == EPropertyType::Struct)
    {
        Result.Table = LPropertyCommandsLibrary::List(*Target->Property->Struct, Target->Property->GetAddress(Target->Object));
        return Result;
    }
    Result.Message = LPropertyCommandsLibrary::Write(*Target);
    return Result;
}

TResult<FCommandResult> MWorldCommandRunner::ResetProperty(const FCommandArguments& Arguments)
{
    const TResult<FEntity> Entity = GetEntity(Arguments);
    ENGINE_RETURN_IF_ERROR(Entity);
    const FString& Path = Arguments.GetArgument("path");
    const TResult<FPropertyTarget> Target = FindEditable(*Entity, Path);
    ENGINE_RETURN_IF_ERROR(Target);
    if (Target->Owner == nullptr)
    {
        return MakeError("{} is an element of a list, which has no default; set it, or reset the whole list.", Path);
    }
    GetTransactions().Modify(*Entity);
    Entity->MarkChanged();
    LReflectionLibrary::ResetToDefault(*Target->Owner, *Target->Property, Target->Object);
    MComponentRegistry::ValidateBehaviors(*Entity);
    GetWorld().RefreshTransforms();
    return FCommandResult(FString::Format("Reset {} of '{}'.", Path, Entity->GetName()), Entity->GetNumber());
}

TResult<FCommandResult> MWorldCommandRunner::SetProperty(const FCommandArguments& Arguments)
{
    const TResult<FEntity> Entity = GetEntity(Arguments);
    ENGINE_RETURN_IF_ERROR(Entity);
    ENGINE_RETURN_IF_ERROR(FindEditable(*Entity, Arguments.GetArgument("path")));
    GetTransactions().Modify(*Entity);
    return WriteValue(*Entity, Arguments);
}

TResult<FCommandResult> MWorldCommandRunner::SetPlayedProperty(const FCommandArguments& Arguments)
{
    const TResult<FEntity> Entity = GetShownEntity(Arguments);
    ENGINE_RETURN_IF_ERROR(Entity);
    TResult<FCommandResult> Set = WriteValue(*Entity, Arguments);
    if (Set.IsOk())
    {
        Set->Message += " This is in the game that plays, so it is gone when it stops.";
    }
    return Set;
}

TResult<FCommandResult> MWorldCommandRunner::WriteValue(FEntity Entity, const FCommandArguments& Arguments) const
{
    const FString& Path = Arguments.GetArgument("path");
    const TResult<FPropertyTarget> Target = FindEditable(Entity, Path);
    ENGINE_RETURN_IF_ERROR(Target);
    const FPropertyInfo& Property = *Target->Property;
    Entity.MarkChanged();
    const FString Old = LPropertyCommandsLibrary::Write(*Target);
    const TResult<FString> Value = LPropertyCommandsLibrary::ReadWords(*Context.Assets, Property, Arguments.GetArgument("value"));
    ENGINE_RETURN_IF_ERROR(Value);
    const TResult<FString> Text = GetValueText(*Entity.GetWorld(), Property, *Value);
    ENGINE_RETURN_IF_ERROR(Text);
    ENGINE_RETURN_IF_ERROR(LPropertyCommandsLibrary::Set(*Target, Path, *Text));
    MComponentRegistry::ValidateBehaviors(Entity);
    Entity.GetWorld()->RefreshTransforms();
    const FString Message = Property.Type == EPropertyType::Struct ? FString::Format("Set {} of '{}'.", Path, Entity.GetName())
                                    : FString::Format("Set {} of '{}': {} \xE2\x86\x92 {}.", Path, Entity.GetName(),
                                          Old, LPropertyCommandsLibrary::Write(*Target));
    return FCommandResult(Message, Entity.GetNumber());
}

TResult<FString> MWorldCommandRunner::GetValueText(MWorld& World, const FPropertyInfo& Property, const FString& Text)
{
    const FString Unquoted = Text.Replace("\"", "");
    if (Property.Type != EPropertyType::EntityRef || Text.IsEmpty() || FEntityId::Parse(Unquoted).IsSet())
    {
        return Text;
    }
    const TResult<FEntity> Named = LWorldCommandsLibrary::FindEntity(World, Unquoted);
    ENGINE_RETURN_IF_ERROR(Named);
    if (!Named->GetId().IsValid())
    {
        return MakeError(
            "'{}' has no id, so nothing can point at it: it was made by the game while it plays.", Named->GetName());
    }
    return FString::Format("\"{}\"", Named->GetId().ToString());
}

void MWorldCommandRunner::RegisterComponentCommands(MCommandRegistry& Commands, const TSharedPtr<MWorldCommandRunner>& Runner)
{
    const FAuthoringCommandContext& Context = Runner->Context;
    const FCommandInput Entity = LWorldCommandsLibrary::GetEntityInput();
    const FCommandInput Path = FCommandInput::MakeRequired(
        "path", "text", "The component, then the property, such as Sprite.Tint or Transform.Local.Location");
    const FCommandInput Component = FCommandInput::MakeRequired(
        "component", "text", "The component's name, such as Sprite, or its type, such as CSpriteComponent");

    FCommandDesc AddComponent("component.add", "Add Component");
    AddComponent.Category = "Component";
    AddComponent.Description = "Gives an entity a registered component, with its default values.";
    AddComponent.Inputs = {Entity, Component};
    LAuthoringCommandsLibrary::RegisterEdit(Commands, MoveTemp(AddComponent), Context,
        [Runner](const FCommandArguments& Arguments)
    {
        return Runner->AddOrRemove(Arguments, true);
    });

    FCommandDesc RemoveComponent("component.remove", "Remove Component");
    RemoveComponent.Category = "Component";
    RemoveComponent.Description = "Takes a component away from an entity. Every entity keeps its name.";
    RemoveComponent.Inputs = {Entity, Component};
    RemoveComponent.bDestructive = true;
    LAuthoringCommandsLibrary::RegisterEdit(Commands, MoveTemp(RemoveComponent), Context,
        [Runner](const FCommandArguments& Arguments)
    {
        return Runner->AddOrRemove(Arguments, false);
    });

    FCommandDesc AddParts("mesh.addparts", "Split Mesh into Parts");
    AddParts.Category = "Entity";
    AddParts.Description = "Adds one child entity per mesh part.";
    AddParts.Inputs = {Entity};
    LAuthoringCommandsLibrary::RegisterEdit(Commands, MoveTemp(AddParts), Context,
        MCommandRegistry::Bind(Runner, &MWorldCommandRunner::AddParts));

    FCommandDesc GetProperty("property.get", "Get Property");
    GetProperty.Category = "Property";
    GetProperty.Description = "Reads one value of an entity, or with only a component, such as Transform, each of its values. While the "
        "game plays, it reads the game.";
    GetProperty.Inputs = {Path, Entity};
    GetProperty.bReadsOnly = true;
    GetProperty.Run = MCommandRegistry::Bind(Runner, &MWorldCommandRunner::GetProperty);
    Commands.Register(MoveTemp(GetProperty));

    FCommandDesc SetProperty("property.set", "Set Property");
    SetProperty.Category = "Property";
    SetProperty.Description = "Writes one reflected property that can be edited. The value's form and the ClampMin and "
        "ClampMax limits are checked first.";
    SetProperty.Inputs = {
        Entity,
        Path,
        FCommandInput::MakeRequired("value", "reflected value",
            "As saved files write it, such as 1.5, [0, 120, 0], \"#FF8000FF\" or \"Text\""),
    };
    LAuthoringCommandsLibrary::RegisterEdit(Commands, MoveTemp(SetProperty), Context,
        MCommandRegistry::Bind(Runner, &MWorldCommandRunner::SetProperty));

    // Only a tool that plays has another world to show
    if (Context.GetShownWorld)
    {
        FCommandDesc SetPlayed("play.set", "Set a Value of the Game");
        SetPlayed.Category = "Play";
        SetPlayed.Description = "Writes one property of the game that plays, to try a value out. The scene keeps its own, so the change is "
            "gone when the game stops.";
        SetPlayed.Inputs = {Path, FCommandInput::MakeRequired("value", "reflected value", "As for property.set, such as 1.5 or [0, 120, 0]"), Entity};
        SetPlayed.RunsWhen = "while the game plays";
        SetPlayed.CanRun = [Runner]()
        {
            return &Runner->GetShownWorld() != &Runner->GetWorld();
        };
        SetPlayed.Run = MCommandRegistry::Bind(Runner, &MWorldCommandRunner::SetPlayedProperty);
        Commands.Register(MoveTemp(SetPlayed));
    }

    FCommandDesc ResetProperty("property.reset", "Reset to Default");
    ResetProperty.Category = "Property";
    ResetProperty.Description = "Sets a property back to its type's default value.";
    ResetProperty.Inputs = {Entity, Path};
    LAuthoringCommandsLibrary::RegisterEdit(Commands, MoveTemp(ResetProperty), Context,
        MCommandRegistry::Bind(Runner, &MWorldCommandRunner::ResetProperty));
}
