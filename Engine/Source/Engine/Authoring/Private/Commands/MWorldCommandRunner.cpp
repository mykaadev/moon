#include "Commands/MWorldCommandRunner.h"

#include "Commands/Library/FAssetFiles.h"
#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Reflection/Library/FPropertyText.h"
#include "Scenes/Library/FScene.h"

TResult<TArray<MEntity>> MWorldCommandRunner::GetEntities(const MCommandArguments& Arguments) const
{
    TArray<MEntity> Entities;
    if (Arguments.FindArgument("entity") != nullptr)
    {
        const TResult<MEntity> One = GetEntity(Arguments);
        ENGINE_RETURN_IF_ERROR(One);
        Entities.Add(*One);
        return Entities;
    }
    if (const FString* const List = Arguments.FindArgument("entities"))
    {
        for (const FString& Reference : List->Split(",", true))
        {
            const TResult<MEntity> Found = FWorldCommands::FindEntity(GetWorld(), Reference.View().TrimStartAndEnd());
            ENGINE_RETURN_IF_ERROR(Found);
            Entities.AddUnique(*Found);
        }
        return Entities;
    }

    // Without a list, every selected entity of this world
    if (Context.GetSelectedEntities)
    {
        for (const MEntity Entity : Context.GetSelectedEntities())
        {
            if (Entity.IsValid() && Entity.GetWorld() == &GetWorld())
            {
                Entities.AddUnique(Entity);
            }
        }
        if (!Entities.IsEmpty())
        {
            return Entities;
        }
    }
    const TResult<MEntity> Selected = GetEntity(Arguments, "entities");
    ENGINE_RETURN_IF_ERROR(Selected);
    Entities.Add(*Selected);
    return Entities;
}

MEntity MWorldCommandRunner::MakeEntity(FStringView Name, const FTransform& Local, MEntity Parent) const
{
    const MEntity Entity = GetWorld().CreateEntity(FWorldCommands::MakeUniqueName(GetWorld(), Name));
    GetTransactions().Created(Entity);
    Entity.SetId(FEntityId::New());
    Entity.AddComponent<FTransformComponent>({.Local = Local});
    Entity.SetParent(Parent);
    return Entity;
}

TResult<FCommandResult> MWorldCommandRunner::Create(const MCommandArguments& Arguments)
{
    const TResult<FVector> Location = FWorldCommands::ReadLocation(Arguments, Context.GetNewLocation);
    ENGINE_RETURN_IF_ERROR(Location);
    const TResult<MEntity> Parent = FWorldCommands::GetOptionalEntity(GetWorld(), Arguments, "parent");
    ENGINE_RETURN_IF_ERROR(Parent);
    const FString* const Name = Arguments.FindArgument("name");
    const MEntity Entity = MakeEntity(Name != nullptr && !Name->IsEmpty() ? FStringView(*Name) : FStringView("Entity"),
        {*Location, FQuat::Identity(), FVector::One()}, *Parent);
    GetWorld().RefreshTransforms();
    FWorldCommands::Select(Context.Select, Entity);
    return FCommandResult{.Message = FString::Format("Created '{}'.", Entity.GetName()), .Entity = Entity.GetNumber()};
}

TResult<FCommandResult> MWorldCommandRunner::Rename(const MCommandArguments& Arguments)
{
    const TResult<MEntity> Entity = GetEntity(Arguments);
    ENGINE_RETURN_IF_ERROR(Entity);
    const FString Old(Entity->GetName());
    GetTransactions().Modify(*Entity);
    Entity->SetName(*Arguments.FindArgument("name"));
    return FCommandResult{
        .Message = FString::Format("Renamed '{}' to '{}'.", Old, Entity->GetName()), .Entity = Entity->GetNumber()};
}

TResult<FCommandResult> MWorldCommandRunner::Delete(const MCommandArguments& Arguments)
{
    const TResult<TArray<MEntity>> Entities = GetEntities(Arguments);
    ENGINE_RETURN_IF_ERROR(Entities);
    // An instance's entities come from its prefab, so they go only with the whole instance
    for (const MEntity Entity : *Entities)
    {
        const FPrefabLinkComponent* const Link = Entity.FindComponent<FPrefabLinkComponent>();
        if (Link == nullptr || Link->Path.IsEmpty())
        {
            continue;
        }
        if (const MEntity Root = MPrefabLibrary::FindInstanceRoot(Entity); Root.IsValid())
        {
            return MakeError("'{}' is part of the instance '{}': switch it off with entity.setActive, delete the whole "
                             "instance, or unpack it first with prefab.unpack.",
                Entity.GetName(), Root.GetName());
        }
    }
    for (const MEntity Entity : *Entities)
    {
        GetTransactions().Modify(Entity);
    }
    const FString First((*Entities)[0].GetName());
    for (const MEntity Entity : *Entities)
    {
        Entity.Destroy();
    }
    FWorldCommands::Select(Context.Select, MEntity());
    return FCommandResult{.Message = Entities->Num() == 1 ? FString::Format("Deleted '{}'.", First)
                                                          : FString::Format("Deleted {} entities.", Entities->Num())};
}

TResult<FCommandResult> MWorldCommandRunner::Duplicate(const MCommandArguments& Arguments)
{
    // The named entity, or every selected one
    const TResult<TArray<MEntity>> Sources = GetEntities(Arguments);
    ENGINE_RETURN_IF_ERROR(Sources);
    TArray<MEntity> Copies;
    for (const MEntity Source : *Sources)
    {
        const TResult<MEntity> Copy = DuplicateOne(Source);
        ENGINE_RETURN_IF_ERROR(Copy);
        Copies.Add(*Copy);
    }
    GetWorld().RefreshTransforms();
    if (Copies.Num() > 1 && Context.SelectMany)
    {
        Context.SelectMany(Copies);
    }
    else
    {
        FWorldCommands::Select(Context.Select, Copies.Last());
    }
    const FString Message = Copies.Num() == 1
        ? FString::Format("Duplicated '{}' as '{}'.", (*Sources)[0].GetName(), Copies[0].GetName())
        : FString::Format("Duplicated {} entities.", Copies.Num());
    return FCommandResult{.Message = Message, .Entity = Copies.Last().GetNumber()};
}

TResult<MEntity> MWorldCommandRunner::DuplicateOne(MEntity Source) const
{
    if (Source.HasComponent<FGeneratedComponent>())
    {
        return MakeError("'{}' was made by a subsystem or tool, which makes it again; duplicate what made it instead.",
            Source.GetName());
    }
    // An instance's root makes a whole new instance with the same values; any other entity a copy of its parts
    const FString Name = FWorldCommands::MakeUniqueName(GetWorld(), Source.GetName());
    const MEntity Sources[] = {Source};
    const TResult<TArray<MEntity>> Made = FScene::CopyObjects(Sources, GetWorld(), *Context.Types, Context.Prefabs);
    ENGINE_RETURN_IF_ERROR(Made);
    const MEntity Copy = (*Made)[0];
    FWorldCommands::RecordCreated(GetTransactions(), Copy);
    Copy.SetName(Name);
    Copy.SetParent(Source.GetParent());
    return Copy;
}

TResult<FCommandResult> MWorldCommandRunner::List(const MCommandArguments&)
{
    TArray<FString> Lines;
    GetWorld().Each<FNameComponent>(
        [this, &Lines](MEntity Entity, const FNameComponent&)
    {
        Lines.Add(DescribeEntity(Entity));
    });
    Lines.Sort();
    return FCommandResult{
        .Message = Lines.IsEmpty() ? FString("The world has no entities.") : FString::Join(Lines, "\n")};
}

FString MWorldCommandRunner::DescribeEntity(MEntity Entity) const
{
    TArray<FString> Components;
    for (const FComponentPart& Part : Context.Types->GetParts(Entity))
    {
        if (Part.Type->Struct != &FReflection::GetStruct<FNameComponent>())
        {
            Components.Add(MComponentRegistry::GetDisplayName(Part));
        }
    }
    TArray<FString> Parts{FString::Format("{} (#{})", Entity.GetName(), Entity.GetNumber()),
        Entity.GetId().IsValid() ? Entity.GetId().ToString() : FString("no id"),
        Components.IsEmpty() ? FString("no components") : FString::Join(Components, ", ")};
    if (Entity.GetParent().IsValid())
    {
        Parts.Add(FString::Format("under {}", Entity.GetParent().GetName()));
    }
    if (!Entity.GetFolder().IsEmpty())
    {
        Parts.Add(FString::Format("in {}", Entity.GetFolder()));
    }
    if (const FPrefabLinkComponent* const Link = Entity.FindComponent<FPrefabLinkComponent>())
    {
        Parts.Add(Link->Path.IsEmpty()
                ? FString("prefab instance")
                : FString::Format("in the instance {}", MPrefabLibrary::FindInstanceRoot(Entity).GetName()));
    }
    return FString::Join(Parts, PartSeparator);
}

TResult<FCommandResult> MWorldCommandRunner::Show(const MCommandArguments& Arguments)
{
    const TResult<MEntity> Entity = GetEntity(Arguments);
    ENGINE_RETURN_IF_ERROR(Entity);
    return FCommandResult{
        .Message = FScene::WriteObject(*Entity, *Context.Types, Context.Prefabs).TrimStartAndEnd(), .Entity = Entity->GetNumber()};
}

TResult<FCommandResult> MWorldCommandRunner::References(const MCommandArguments& Arguments)
{
    const TResult<MEntity> Target = GetEntity(Arguments);
    ENGINE_RETURN_IF_ERROR(Target);
    if (!Target->GetId().IsValid())
    {
        return FCommandResult{
            .Message = FString::Format("'{}' has no id, so nothing can point at it.", Target->GetName()),
            .Entity = Target->GetNumber()};
    }

    // Every other authored entity's components, as they would be saved; a child's parent is not a reference
    const FString IdText = Target->GetId().ToString();
    TArray<FString> Places;
    for (const MEntity Entity : GetWorld().GetAuthoredEntities())
    {
        if (Entity == *Target)
        {
            continue;
        }
        const FString Text = FScene::WriteObject(Entity, *Context.Types);
        for (const FAssetFiles::FTextReference& Found : FAssetFiles::FindInText(Text, IdText))
        {
            if (!Found.Field.StartsWith("Object."))
            {
                Places.Add(FString::Format("{} ({})", Entity.GetName(), Found.Field));
            }
        }
    }
    const FString Message = Places.IsEmpty()
        ? FString::Format("Nothing points at '{}'.", Target->GetName())
        : FString::Format("'{}' is referenced by {}.", Target->GetName(), FString::Join(Places, ", "));
    return FCommandResult{.Message = Message, .Entity = Target->GetNumber()};
}

TResult<FCommandResult> MWorldCommandRunner::MoveToFolder(const MCommandArguments& Arguments)
{
    const TResult<TArray<MEntity>> Entities = GetEntities(Arguments);
    ENGINE_RETURN_IF_ERROR(Entities);
    const FString* const Folder = Arguments.FindArgument("folder");
    const FString Target = Folder != nullptr ? Folder->TrimStartAndEnd() : FString();
    for (const MEntity Entity : *Entities)
    {
        GetTransactions().Modify(Entity);
        Entity.SetFolder(Target);
    }
    const FStringView Noun = Entities->Num() == 1 ? "entity" : "entities";
    const FString Message = Target.IsEmpty() ? FString::Format("Took {} {} out of their folder.", Entities->Num(), Noun)
                                             : FString::Format("Moved {} {} to {}.", Entities->Num(), Noun, Target);
    return FCommandResult{.Message = Message, .Entity = (*Entities)[0].GetNumber()};
}

TResult<FCommandResult> MWorldCommandRunner::SetActive(const MCommandArguments& Arguments)
{
    const TResult<MEntity> Entity = GetEntity(Arguments);
    ENGINE_RETURN_IF_ERROR(Entity);
    const FString& Value = *Arguments.FindArgument("active");
    if (Value != "true" && Value != "false")
    {
        return MakeError("--active must be true or false.");
    }
    GetTransactions().Modify(*Entity);
    Entity->SetActive(Value == "true");
    return FCommandResult{
        .Message = FString::Format("Switched '{}' {}.", Entity->GetName(), Value == "true" ? "on" : "off"),
        .Entity = Entity->GetNumber()};
}

TResult<FCommandResult> MWorldCommandRunner::RenameFolder(const MCommandArguments& Arguments)
{
    const FString& Folder = *Arguments.FindArgument("folder");
    const FString Name = Arguments.FindArgument("name")->TrimStartAndEnd();
    if (Name.IsEmpty())
    {
        return MakeError("A folder needs a name.");
    }
    TArray<MEntity> Entities;
    GetWorld().Each<FEntityFolderComponent>(
        [&Entities, &Folder](MEntity Entity, const FEntityFolderComponent& Component)
    {
        if (Component.Folder == Folder)
        {
            Entities.Add(Entity);
        }
    });
    if (Entities.IsEmpty())
    {
        return MakeError("No entity is in the folder '{}'.", Folder);
    }
    for (const MEntity Entity : Entities)
    {
        GetTransactions().Modify(Entity);
        Entity.SetFolder(Name);
    }
    return FCommandResult{.Message = FString::Format("Renamed the folder {} to {}.", Folder, Name)};
}

void MWorldCommandRunner::RegisterEntityCommands(MCommands& Commands, const TSharedPtr<MWorldCommandRunner>& Runner)
{
    const TFunction<bool()>& CanEdit = Runner->Context.CanEdit;
    const FCommandInput Entity = FWorldCommands::GetEntityInput();
    const FCommandInput Entities = FWorldCommands::GetEntitiesInput();
    const FCommandInput Name{.Name = "name", .Type = "text", .bRequired = true};
    Commands.Register({.Id = "entity.create",
        .Title = "Create Entity",
        .Category = "Entity",
        .Description = "Adds an entity with a transform to the world.",
        .Shortcut = "Ctrl Shift N",
        .Inputs = {{.Name = "name",
                       .Type = "text",
                       .Description = "Its name; a number follows when another entity has it. Without it, \"Entity\""},
            {.Name = "parent", .Type = "entity", .Description = "The entity it goes under"},
            {.Name = "location",
                .Type = "vector",
                .Description = "Where it goes, such as [0, 120, 0]. Without it, the middle of the view"}},
        .bUndoable = true,
        .CanRun = CanEdit,
        .Run = MCommands::Bind(Runner, &MWorldCommandRunner::Create)});
    Commands.Register({.Id = "entity.rename",
        .Title = "Rename Entity",
        .Category = "Entity",
        .Description = "Changes the name. The entity, and every reference to it, stay the same.",
        .Inputs = {Entity, Name},
        .bUndoable = true,
        .CanRun = CanEdit,
        .Run = MCommands::Bind(Runner, &MWorldCommandRunner::Rename)});
    Commands.Register({.Id = "entity.delete",
        .Title = "Delete",
        .Category = "Entity",
        .Description = "Removes entities and their children.",
        .Shortcut = "Del",
        .Inputs = {Entities},
        .bUndoable = true,
        .bDestructive = true,
        .CanRun = CanEdit,
        .Run = MCommands::Bind(Runner, &MWorldCommandRunner::Delete)});
    Commands.Register({.Id = "entity.duplicate",
        .Title = "Duplicate",
        .Category = "Entity",
        .Description = "Adds a copy of an entity and its registered components, under the same parent; without "
                       "--entity, a copy of each selected entity.",
        .Shortcut = "Ctrl D",
        .Inputs = {Entity},
        .bUndoable = true,
        .CanRun = CanEdit,
        .Run = MCommands::Bind(Runner, &MWorldCommandRunner::Duplicate)});
    Commands.Register({.Id = "entity.list",
        .Title = "List Entities",
        .Category = "Entity",
        .Description = "Lists the world's entities: name and number, id, components, parent, folder.",
        .Run = MCommands::Bind(Runner, &MWorldCommandRunner::List)});
    Commands.Register({.Id = "entity.show",
        .Title = "Show Entity",
        .Category = "Entity",
        .Description = "Shows an entity as its object file would hold it.",
        .Inputs = {Entity},
        .Run = MCommands::Bind(Runner, &MWorldCommandRunner::Show)});
    Commands.Register({.Id = "entity.references",
        .Title = "Show References",
        .Category = "Entity",
        .Description = "Lists the entities whose components point at an entity.",
        .Shortcut = "Alt Shift R",
        .Inputs = {Entity},
        .Run = MCommands::Bind(Runner, &MWorldCommandRunner::References)});
    RegisterClipboardCommands(Commands, Runner);
    Commands.Register({.Id = "entity.move",
        .Title = "Move to Folder",
        .Category = "Entity",
        .Description = "Puts entities in an Outliner folder. Folders only organize the Outliner; they have no "
                       "transform and are not part of the game.",
        .Inputs = {Entities,
            {.Name = "folder",
                .Type = "text",
                .Description = "The folder, such as Enemies. Without it, the entities leave their folder"}},
        .bUndoable = true,
        .CanRun = CanEdit,
        .Run = MCommands::Bind(Runner, &MWorldCommandRunner::MoveToFolder)});
    Commands.Register({.Id = "entity.setActive",
        .Title = "Set Active",
        .Category = "Entity",
        .Description = "Switches an entity on or off. An entity that is off is not drawn, nor are its children, and "
                       "their behaviors do not run.",
        .Inputs = {Entity, {.Name = "active", .Type = "bool", .bRequired = true}},
        .bUndoable = true,
        .CanRun = CanEdit,
        .Run = MCommands::Bind(Runner, &MWorldCommandRunner::SetActive)});
    Commands.Register({.Id = "folder.rename",
        .Title = "Rename Folder",
        .Category = "Entity",
        .Description = "Renames an Outliner folder, for every entity in it.",
        .Inputs = {{.Name = "folder", .Type = "text", .bRequired = true}, Name},
        .bUndoable = true,
        .CanRun = CanEdit,
        .Run = MCommands::Bind(Runner, &MWorldCommandRunner::RenameFolder)});
}
