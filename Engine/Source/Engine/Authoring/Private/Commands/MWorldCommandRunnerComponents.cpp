#include "Commands/MWorldCommandRunner.h"

#include "Assets/MAssetLoader.h"
#include "Commands/Library/FAuthoringCommands.h"
#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "Meshes/Library/FMeshes.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Reflection/Library/FPropertyText.h"

TResult<FCommandResult> MWorldCommandRunner::AddParts(const MCommandArguments& Arguments)
{
    const TResult<MEntity> Found = GetEntity(Arguments);
    ENGINE_RETURN_IF_ERROR(Found);
    const MEntity Owner = *Found;
    const FStaticMeshComponent* const Body = Owner.FindComponent<FStaticMeshComponent>();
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
    const FStaticMeshComponent Template = *Body;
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
    FWorldCommands::Select(Context.Select, Owner);
    const FString Message = Added == 0
        ? FString::Format("'{}' has an entity for each of its {} parts already.", Owner.GetName(), Data.Parts.Num())
        : FString::Format("Added {} part entities under '{}'.", Added, Owner.GetName());
    return FCommandResult(Message, Owner.GetNumber());
}

int32 MWorldCommandRunner::AddPartEntities(
    MEntity Owner, const FStaticMeshComponent& Template, const FMeshData& Data) const
{
    // Parents come first, so the entity of the part each hangs from is made before it
    const TArray<FString> Names = FMeshes::GetPartNames(Data);
    TArray<MEntity> PartEntities;
    PartEntities.SetNum(Data.Parts.Num());
    int32 Added = 0;
    for (int32 Index = 0; Index < Data.Parts.Num(); ++Index)
    {
        const int32 ParentPart = Data.Parts[Index].Parent;
        const MEntity Parent = PartEntities.IsValidIndex(ParentPart) ? PartEntities[ParentPart] : Owner;
        PartEntities[Index] = Parent.FindPartChild(Names[Index]);
        if (PartEntities[Index].IsValid())
        {
            continue;
        }
        const FTransform Rest = FMeshes::GetNodeTransform(Data, Data.Parts[Index].Node);
        const FTransform Local = Data.Parts.IsValidIndex(ParentPart)
            ? Rest.GetRelativeTo(FMeshes::GetNodeTransform(Data, Data.Parts[ParentPart].Node))
            : Rest;
        const MEntity Entity = MakeEntity(FMeshes::GetPartDisplayName(Names[Index]), Local, Parent);
        FStaticMeshComponent Piece = Template;
        Piece.Part = Names[Index];
        Entity.AddComponent<FStaticMeshComponent>(MoveTemp(Piece));
        PartEntities[Index] = Entity;
        ++Added;
    }
    return Added;
}

TResult<FCommandResult> MWorldCommandRunner::AddOrRemove(const MCommandArguments& Arguments, bool bAdd)
{
    const TResult<MEntity> Entity = GetEntity(Arguments);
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

TResult<void> MWorldCommandRunner::CheckComponentChange(MEntity Entity, FStringView Name,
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
    if (!bAdd && Type->Struct == &FReflection::GetStruct<FNameComponent>())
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

bool MWorldCommandRunner::IsFromPrefab(MEntity Entity, FStringView Key) const
{
    const FPrefabLinkComponent* const Link = Entity.FindComponent<FPrefabLinkComponent>();
    if (Link == nullptr || Context.Prefabs == nullptr)
    {
        return false;
    }
    const MEntity Base = Context.Prefabs->FindPath(Link->Prefab, Link->Path);
    return Base.IsValid() && Context.Types->FindPart(Base, Key).IsSet();
}

TResult<FPropertyTarget> MWorldCommandRunner::FindEditable(MEntity Entity, FStringView Path) const
{
    const TResult<FPropertyTarget> Target = FWorldCommands::FindProperty(*Context.Types, Entity, Path);
    ENGINE_RETURN_IF_ERROR(Target);
    if (!Target->Property->bEditable)
    {
        return MakeError("{} cannot be edited.", Path);
    }
    return Target;
}

TResult<FCommandResult> MWorldCommandRunner::GetProperty(const MCommandArguments& Arguments)
{
    const TResult<MEntity> Entity = GetShownEntity(Arguments);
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
        Result.Table = ListProperties(*Part->Type->Struct, Part->Object);
        return Result;
    }
    const TResult<FPropertyTarget> Target = FWorldCommands::FindProperty(*Context.Types, *Entity, Path);
    ENGINE_RETURN_IF_ERROR(Target);
    const void* const Value = Target->Property->GetAddress(Target->Object);
    if (Target->Property->Type == EPropertyType::Struct)
    {
        Result.Table = ListProperties(*Target->Property->Struct, Value);
        return Result;
    }
    Result.Message = WriteProperty(*Target->Property, Value);
    return Result;
}

FCommandTable MWorldCommandRunner::ListProperties(const FStructInfo& Struct, const void* Object)
{
    FCommandTable Table;
    Table.Columns = {"Property", "Value"};
    for (const FPropertyInfo& Property : Struct.Properties)
    {
        Table.Rows.Add({FString(Property.Name), WriteProperty(Property, Property.GetAddress(const_cast<void*>(Object)))});
    }
    return Table;
}

FString MWorldCommandRunner::WriteProperty(const FPropertyInfo& Property, const void* Value)
{
    return Property.Type == EPropertyType::Struct ? FPropertyText::WriteInlineTable(*Property.Struct, Value)
                                                  : FPropertyText::WriteValue(Property, Value);
}

TResult<FCommandResult> MWorldCommandRunner::ResetProperty(const MCommandArguments& Arguments)
{
    const TResult<MEntity> Entity = GetEntity(Arguments);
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
    FReflection::ResetToDefault(*Target->Owner, *Target->Property, Target->Object);
    MComponentRegistry::ValidateBehaviors(*Entity);
    GetWorld().RefreshTransforms();
    return FCommandResult(FString::Format("Reset {} of '{}'.", Path, Entity->GetName()), Entity->GetNumber());
}

TResult<FCommandResult> MWorldCommandRunner::SetProperty(const MCommandArguments& Arguments)
{
    const TResult<MEntity> Entity = GetEntity(Arguments);
    ENGINE_RETURN_IF_ERROR(Entity);
    ENGINE_RETURN_IF_ERROR(FindEditable(*Entity, Arguments.GetArgument("path")));
    GetTransactions().Modify(*Entity);
    return WriteValue(*Entity, Arguments);
}

TResult<FCommandResult> MWorldCommandRunner::SetPlayedProperty(const MCommandArguments& Arguments)
{
    const TResult<MEntity> Entity = GetShownEntity(Arguments);
    ENGINE_RETURN_IF_ERROR(Entity);
    TResult<FCommandResult> Set = WriteValue(*Entity, Arguments);
    if (Set.IsOk())
    {
        Set->Message += " This is in the game that plays, so it is gone when it stops.";
    }
    return Set;
}

TResult<FCommandResult> MWorldCommandRunner::WriteValue(MEntity Entity, const MCommandArguments& Arguments) const
{
    const FString& Path = Arguments.GetArgument("path");
    const TResult<FPropertyTarget> Target = FindEditable(Entity, Path);
    ENGINE_RETURN_IF_ERROR(Target);
    const FPropertyInfo& Property = *Target->Property;
    void* const Value = Property.GetAddress(Target->Object);
    Entity.MarkChanged();

    // A value that is not of the property's form, or outside its limits, leaves it as it was
    const bool bStruct = Property.Type == EPropertyType::Struct;
    const FString Old = bStruct ? FString() : FPropertyText::WriteValue(Property, Value);
    const TResult<FString> Text = GetValueText(*Entity.GetWorld(), Property, Arguments.GetArgument("value"));
    ENGINE_RETURN_IF_ERROR(Text);
    const TArray<FPropertyProblem> Before = FPropertyText::FindProblems(Property, Value, Path);
    const TResult<void> Read = FPropertyText::ReadValue(Property, Value, *Text);
    TResult<void> Kept = Read.IsError() ? Read : FWorldCommands::CheckLimits(Property, Value, Path);
    if (Kept.IsOk())
    {
        // Text that a file held may stay, but a command adds none that nothing can read
        const TArray<FPropertyProblem> After = FPropertyText::FindProblems(Property, Value, Path);
        if (After.Num() > Before.Num())
        {
            Kept = MakeError("{} {}.", After.Last().Path, After.Last().Message);
        }
    }
    if (Kept.IsError())
    {
        if (!bStruct)
        {
            (void)FPropertyText::ReadValue(Property, Value, Old);
        }
        return Kept.GetError();
    }
    MComponentRegistry::ValidateBehaviors(Entity);
    Entity.GetWorld()->RefreshTransforms();
    const FString Message = bStruct ? FString::Format("Set {} of '{}'.", Path, Entity.GetName())
                                    : FString::Format("Set {} of '{}': {} \xE2\x86\x92 {}.", Path, Entity.GetName(),
                                          Old, FPropertyText::WriteValue(Property, Value));
    return FCommandResult(Message, Entity.GetNumber());
}

TResult<FString> MWorldCommandRunner::GetValueText(MWorld& World, const FPropertyInfo& Property, const FString& Text)
{
    const FString Unquoted = Text.Replace("\"", "");
    if (Property.Type != EPropertyType::EntityRef || Text.IsEmpty() || FEntityId::Parse(Unquoted).IsSet())
    {
        return Text;
    }
    const TResult<MEntity> Named = FWorldCommands::FindEntity(World, Unquoted);
    ENGINE_RETURN_IF_ERROR(Named);
    if (!Named->GetId().IsValid())
    {
        return MakeError(
            "'{}' has no id, so nothing can point at it: it was made by the game while it plays.", Named->GetName());
    }
    return FString::Format("\"{}\"", Named->GetId().ToString());
}

void MWorldCommandRunner::RegisterComponentCommands(MCommands& Commands, const TSharedPtr<MWorldCommandRunner>& Runner)
{
    const FAuthoringCommandContext& Context = Runner->Context;
    const FCommandInput Entity = FWorldCommands::GetEntityInput();
    const FCommandInput Path = FCommandInput::MakeRequired(
        "path", "text", "The component, then the property, such as Sprite.Tint or Transform.Local.Location");
    const FCommandInput Component = FCommandInput::MakeRequired(
        "component", "text", "The component's name, such as Sprite, or its type, such as FSpriteComponent");

    FCommandDesc AddComponent("component.add", "Add Component");
    AddComponent.Category = "Component";
    AddComponent.Description = "Gives an entity a registered component, with its default values.";
    AddComponent.Inputs = {Entity, Component};
    FAuthoringCommands::RegisterEdit(Commands, MoveTemp(AddComponent), Context,
        [Runner](const MCommandArguments& Arguments)
    {
        return Runner->AddOrRemove(Arguments, true);
    });

    FCommandDesc RemoveComponent("component.remove", "Remove Component");
    RemoveComponent.Category = "Component";
    RemoveComponent.Description = "Takes a component away from an entity. Every entity keeps its name.";
    RemoveComponent.Inputs = {Entity, Component};
    RemoveComponent.bDestructive = true;
    FAuthoringCommands::RegisterEdit(Commands, MoveTemp(RemoveComponent), Context,
        [Runner](const MCommandArguments& Arguments)
    {
        return Runner->AddOrRemove(Arguments, false);
    });

    FCommandDesc AddParts("mesh.addparts", "Split Mesh into Parts");
    AddParts.Category = "Entity";
    AddParts.Description = "Adds one child entity per mesh part.";
    AddParts.Inputs = {Entity};
    FAuthoringCommands::RegisterEdit(Commands, MoveTemp(AddParts), Context,
        MCommands::Bind(Runner, &MWorldCommandRunner::AddParts));

    FCommandDesc GetProperty("property.get", "Get Property");
    GetProperty.Category = "Property";
    GetProperty.Description = "Reads one value of an entity, or with only a component, such as Transform, each of its values. While the "
        "game plays, it reads the game.";
    GetProperty.Inputs = {Path, Entity};
    GetProperty.bReadsOnly = true;
    GetProperty.Run = MCommands::Bind(Runner, &MWorldCommandRunner::GetProperty);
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
    FAuthoringCommands::RegisterEdit(Commands, MoveTemp(SetProperty), Context,
        MCommands::Bind(Runner, &MWorldCommandRunner::SetProperty));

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
        SetPlayed.Run = MCommands::Bind(Runner, &MWorldCommandRunner::SetPlayedProperty);
        Commands.Register(MoveTemp(SetPlayed));
    }

    FCommandDesc ResetProperty("property.reset", "Reset to Default");
    ResetProperty.Category = "Property";
    ResetProperty.Description = "Sets a property back to its type's default value.";
    ResetProperty.Inputs = {Entity, Path};
    FAuthoringCommands::RegisterEdit(Commands, MoveTemp(ResetProperty), Context,
        MCommands::Bind(Runner, &MWorldCommandRunner::ResetProperty));
}
