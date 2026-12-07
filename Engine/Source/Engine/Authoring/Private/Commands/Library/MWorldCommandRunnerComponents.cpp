#include "Commands/Library/MWorldCommandRunner.h"

#include "Assets/MAssetLoader.h"
#include "Commands/Library/FWorldCommands.h"
#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "Meshes/Library/FMeshes.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Reflection/Library/FPropertyText.h"

TResult<FCommandResult> MWorldCommandRunner::AddParts(const MCommandArguments& Arguments) const
{
    const TResult<MEntity> Found = GetEntity(Arguments);
    if (Found.IsError())
    {
        return Found.GetError();
    }
    const MEntity Owner = *Found;
    const FStaticMeshComponent* const Body = Owner.Find<FStaticMeshComponent>();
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
    if (Loaded.IsError())
    {
        return Loaded.GetError();
    }
    const FMeshData& Data = **Loaded;
    if (Data.Parts.IsEmpty())
    {
        return MakeError(
            "The mesh of '{}' has no parts: its moving pieces need nodes named PART_ in the art.", Owner.GetName());
    }
    const int32 Added = AddPartEntities(Owner, Template, Data);
    GetWorld().RefreshTransforms();
    Select(Owner);
    const FString Message = Added == 0
        ? FString::Format("'{}' has an entity for each of its {} parts already.", Owner.GetName(), Data.Parts.Num())
        : FString::Format("Added {} part entities under '{}'.", Added, Owner.GetName());
    return FCommandResult{.Message = Message, .Entity = Owner};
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
        const FStringView Name = Names[Index];
        const MEntity Entity =
            MakeEntity(Name.StartsWith("PART_", ECaseSensitivity::Insensitive) ? Name.Mid(5) : Name, Local, Parent);
        FStaticMeshComponent Piece = Template;
        Piece.Part = Names[Index];
        Entity.Add<FStaticMeshComponent>(MoveTemp(Piece));
        PartEntities[Index] = Entity;
        ++Added;
    }
    return Added;
}

TResult<FCommandResult> MWorldCommandRunner::AddOrRemove(const MCommandArguments& Arguments, bool bAdd) const
{
    const TResult<MEntity> Entity = GetEntity(Arguments);
    if (Entity.IsError())
    {
        return Entity.GetError();
    }
    // A behavior can be added again; a part is removed by its key, such as Spinner-2
    const FString& Name = *Arguments.Find("component");
    const TOptional<FComponentPart> Part = Context.Types->FindPart(*Entity, Name);
    const FComponentType* const Type = Part.IsSet() ? Part->Type : Context.Types->FindPartType(Name);
    if (const TResult<void> Checked = CheckComponentChange(*Entity, Name, Part, Type, bAdd); Checked.IsError())
    {
        return Checked.GetError();
    }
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
    return FCommandResult{.Message = Message, .Entity = *Entity};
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
        return MakeError("{} belongs to the scene: change it in World Settings.", Type->Struct->DisplayName);
    }

    // An instance keeps the components its prefab gives it, so the prefab's changes still reach them
    const FPrefabLinkComponent* const Link = Entity.Find<FPrefabLinkComponent>();
    if (bAdd || Link == nullptr || Context.Prefabs == nullptr)
    {
        return {};
    }
    const MEntity Base = Context.Prefabs->FindPath(Link->Prefab, Link->Path);
    if (Base.IsValid() && Context.Types->FindPart(Base, Part->Key).IsSet())
    {
        return MakeError("{} comes from the prefab of '{}': remove it in the prefab, or unpack the instance first with "
                         "prefab.unpack.",
            MComponentRegistry::GetDisplayName(*Part), Entity.GetName());
    }
    return {};
}

TResult<FPropertyTarget> MWorldCommandRunner::FindEditable(MEntity Entity, FStringView Path) const
{
    const TResult<FPropertyTarget> Target = FWorldCommands::FindProperty(*Context.Types, Entity, Path);
    if (Target.IsError())
    {
        return Target.GetError();
    }
    if (!Target->Property->bEditable)
    {
        return MakeError("{} cannot be edited.", Path);
    }
    return Target;
}

TResult<FCommandResult> MWorldCommandRunner::ResetProperty(const MCommandArguments& Arguments) const
{
    const TResult<MEntity> Entity = GetEntity(Arguments);
    if (Entity.IsError())
    {
        return Entity.GetError();
    }
    const FString& Path = *Arguments.Find("path");
    const TResult<FPropertyTarget> Target = FindEditable(*Entity, Path);
    if (Target.IsError())
    {
        return Target.GetError();
    }
    GetTransactions().Modify(*Entity);
    Entity->MarkChanged();
    if (Target->Owner == nullptr)
    {
        return MakeError("{} is an element of a list, which has no default; set it, or reset the whole list.", Path);
    }
    FReflection::ResetToDefault(*Target->Owner, *Target->Property, Target->Object);
    MComponentRegistry::Validate(*Entity);
    GetWorld().RefreshTransforms();
    return FCommandResult{.Message = FString::Format("Reset {} of '{}'.", Path, Entity->GetName()), .Entity = *Entity};
}

TResult<FCommandResult> MWorldCommandRunner::SetProperty(const MCommandArguments& Arguments) const
{
    const TResult<MEntity> Entity = GetEntity(Arguments);
    if (Entity.IsError())
    {
        return Entity.GetError();
    }
    const FString& Path = *Arguments.Find("path");
    const TResult<FPropertyTarget> Target = FindEditable(*Entity, Path);
    if (Target.IsError())
    {
        return Target.GetError();
    }
    const FPropertyInfo& Property = *Target->Property;
    void* const Value = Property.GetAddress(Target->Object);
    GetTransactions().Modify(*Entity);
    Entity->MarkChanged();

    // A value that is not of the property's form, or outside its limits, leaves it as it was
    const bool bStruct = Property.Kind == EPropertyKind::Struct;
    const FString Old = bStruct ? FString() : FPropertyText::WriteValue(Property, Value);
    const TResult<FString> Text = GetValueText(Property, *Arguments.Find("value"));
    if (Text.IsError())
    {
        return Text.GetError();
    }
    const TResult<void> Read = FPropertyText::ReadValue(Property, Value, *Text);
    if (Read.IsError() || !FWorldCommands::IsWithinLimits(Property, Value))
    {
        if (!bStruct)
        {
            (void)FPropertyText::ReadValue(Property, Value, Old);
        }
        return Read.IsError() ? Read.GetError() : GetLimitError(Property, Path);
    }
    MComponentRegistry::Validate(*Entity);
    GetWorld().RefreshTransforms();
    const FString Message = bStruct ? FString::Format("Set {} of '{}'.", Path, Entity->GetName())
                                    : FString::Format("Set {} of '{}': {} \xE2\x86\x92 {}.", Path, Entity->GetName(),
                                          Old, FPropertyText::WriteValue(Property, Value));
    return FCommandResult{.Message = Message, .Entity = *Entity};
}

TResult<FString> MWorldCommandRunner::GetValueText(const FPropertyInfo& Property, const FString& Text) const
{
    const FString Unquoted = Text.Replace("\"", "");
    if (Property.Kind != EPropertyKind::EntityRef || Text.IsEmpty() || FEntityId::Parse(Unquoted).IsSet())
    {
        return Text;
    }
    const TResult<MEntity> Named = FWorldCommands::FindEntity(GetWorld(), Unquoted);
    if (Named.IsError())
    {
        return Named.GetError();
    }
    if (!Named->GetId().IsValid())
    {
        return MakeError(
            "'{}' has no id, so nothing can point at it: it was made by the game while it plays.", Named->GetName());
    }
    return FString::Format("\"{}\"", Named->GetId().ToString());
}

FError MWorldCommandRunner::GetLimitError(const FPropertyInfo& Property, FStringView Path)
{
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

void MWorldCommandRunner::RegisterComponentCommands(MCommands& Commands, const TSharedPtr<MWorldCommandRunner>& Runner)
{
    const TFunction<bool()>& CanEdit = Runner->Context.CanEdit;
    const FCommandInput Entity = GetEntityInput();
    const FCommandInput Path{.Name = "path",
        .Type = "FString",
        .bRequired = true,
        .Description = "The component, then the property, such as Sprite.Tint or Transform.Local.Location"};
    const FCommandInput Component{.Name = "component",
        .Type = "FString",
        .bRequired = true,
        .Description = "The component's name, such as Sprite, or its type, such as FSpriteComponent"};
    Commands.Register({.Id = "component.add",
        .Title = "Add Component",
        .Category = "Component",
        .Description = "Gives an entity a registered component, with its default values.",
        .Inputs = {Entity, Component},
        .bUndoable = true,
        .CanRun = CanEdit,
        .Run = MCommands::Bind(Runner, &MWorldCommandRunner::AddComponent)});
    Commands.Register({.Id = "component.remove",
        .Title = "Remove Component",
        .Category = "Component",
        .Description = "Takes a component away from an entity. Every entity keeps its name.",
        .Inputs = {Entity, Component},
        .bUndoable = true,
        .bDestructive = true,
        .CanRun = CanEdit,
        .Run = MCommands::Bind(Runner, &MWorldCommandRunner::RemoveComponent)});
    Commands.Register({.Id = "mesh.addparts",
        .Title = "Add Part Entities",
        .Category = "Entity",
        .Description = "Gives an entity that draws a mesh one child per part of the mesh (its PART_ pieces), each at "
                       "the part's rest place and drawing only that part, so it can move on its own. Parts that have "
                       "an entity already are skipped.",
        .Inputs = {Entity},
        .bUndoable = true,
        .CanRun = CanEdit,
        .Run = MCommands::Bind(Runner, &MWorldCommandRunner::AddParts)});
    Commands.Register({.Id = "property.set",
        .Title = "Set Property",
        .Category = "Property",
        .Description = "Writes one reflected property that can be edited. The value's form and the ClampMin and "
                       "ClampMax limits are checked first.",
        .Inputs = {Entity, Path,
            {.Name = "value",
                .Type = "reflected value",
                .bRequired = true,
                .Description = "As saved files write it, such as 1.5, [0, 120, 0], \"#FF8000FF\" or \"Text\""}},
        .bUndoable = true,
        .CanRun = CanEdit,
        .Run = MCommands::Bind(Runner, &MWorldCommandRunner::SetProperty)});
    Commands.Register({.Id = "property.reset",
        .Title = "Reset to Default",
        .Category = "Property",
        .Description = "Sets a property back to its type's default value.",
        .Inputs = {Entity, Path},
        .bUndoable = true,
        .CanRun = CanEdit,
        .Run = MCommands::Bind(Runner, &MWorldCommandRunner::ResetProperty)});
}
