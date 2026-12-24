#include "Commands/MWorldCommandRunner.h"

#include "Commands/Library/FIdSearch.h"
#include "Commands/Library/FAuthoringCommands.h"
#include "Commands/MFreeNames.h"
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

    // Each once, also when it is named or selected twice
    TSet<uint32> Numbers;
    if (const FString* const List = Arguments.FindArgument("entities"))
    {
        const TArray<FString> Parts = List->Split(",", true);
        TArray<FStringView> References;
        for (const FString& Part : Parts)
        {
            References.Add(Part.View().TrimStartAndEnd());
        }
        for (const TResult<MEntity>& Found : FWorldCommands::FindEntities(GetWorld(), References))
        {
            ENGINE_RETURN_IF_ERROR(Found);
            if (Numbers.Add(Found->GetNumber()))
            {
                Entities.Add(*Found);
            }
        }
        if (Entities.IsEmpty())
        {
            return MakeError("--entities names no entity.");
        }
        return Entities;
    }

    // Without a list, every selected entity of this world
    if (Context.GetSelectedEntities)
    {
        for (const MEntity Entity : Context.GetSelectedEntities())
        {
            if (Entity.IsValid() && Entity.GetWorld() == &GetWorld() && Numbers.Add(Entity.GetNumber()))
            {
                Entities.Add(Entity);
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
    Entity.AddComponent<FTransformComponent>().Local = Local;
    Entity.SetParent(Parent);
    return Entity;
}

TResult<FCommandResult> MWorldCommandRunner::Create(const MCommandArguments& Arguments)
{
    const TResult<FVector> Location = FWorldCommands::ReadLocation(Arguments, Context.GetNewLocation);
    ENGINE_RETURN_IF_ERROR(Location);
    const TResult<MEntity> Parent = FWorldCommands::GetOptionalEntity(GetWorld(), Arguments, "parent");
    ENGINE_RETURN_IF_ERROR(Parent);
    const FString Name = Arguments.GetArgumentOr("name", "");
    const MEntity Entity = MakeEntity(Name.IsEmpty() ? FStringView("Entity") : Name.View(),
        FTransform(*Location, FQuat::Identity(), FVector::One()), *Parent);
    GetWorld().RefreshTransforms();
    FWorldCommands::Select(Context.Select, Entity);
    return FCommandResult(FString::Format("Created '{}'.", Entity.GetName()), Entity.GetNumber());
}

TResult<FCommandResult> MWorldCommandRunner::Rename(const MCommandArguments& Arguments)
{
    const TResult<MEntity> Entity = GetEntity(Arguments);
    ENGINE_RETURN_IF_ERROR(Entity);
    const FString Name = Arguments.GetArgument("name").TrimStartAndEnd();
    ENGINE_RETURN_IF_ERROR(FWorldCommands::CheckName(Name));
    const FString Old(Entity->GetName());
    GetTransactions().Modify(*Entity);
    Entity->SetName(Name);
    return FCommandResult(FString::Format("Renamed '{}' to '{}'.", Old, Entity->GetName()), Entity->GetNumber());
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
    if (Entities->Num() == 1)
    {
        return FCommandResult(FString::Format("Deleted '{}'.", First));
    }
    return FCommandResult(FString::Format("Deleted {} entities.", Entities->Num()));
}

TResult<FCommandResult> MWorldCommandRunner::Duplicate(const MCommandArguments& Arguments)
{
    // The named entity, or every selected one
    const TResult<TArray<MEntity>> Sources = GetEntities(Arguments);
    ENGINE_RETURN_IF_ERROR(Sources);
    const TArray<MEntity> Roots = GetRoots(*Sources);
    TArray<MEntity> Copies;
    MFreeNames Names(GetWorld());
    for (const MEntity Source : Roots)
    {
        const TResult<MEntity> Copy = DuplicateOne(Source, Names);
        ENGINE_RETURN_IF_ERROR(Copy);
        Copies.Add(*Copy);
    }
    GetWorld().RefreshTransforms();
    SelectMade(Copies);
    const FString Message = Copies.Num() == 1
        ? FString::Format("Duplicated '{}' as '{}'.", Roots[0].GetName(), Copies[0].GetName())
        : FString::Format("Duplicated {} entities.", Copies.Num());
    return FCommandResult(Message, Copies.Last().GetNumber());
}

void MWorldCommandRunner::SelectMade(TArrayView<const MEntity> Made) const
{
    if (Made.Num() > 1 && Context.SelectMany)
    {
        Context.SelectMany(Made);
    }
    else if (Made.Num() > 0)
    {
        FWorldCommands::Select(Context.Select, Made[Made.Num() - 1]);
    }
}

TResult<MEntity> MWorldCommandRunner::DuplicateOne(MEntity Source, MFreeNames& Names) const
{
    if (Source.HasComponent<FGeneratedComponent>())
    {
        return MakeError("'{}' was made by a subsystem or tool, which makes it again; duplicate what made it instead.",
            Source.GetName());
    }
    // The entities under it come too; an instance's root makes a whole new instance with the same values
    TArray<MEntity> Family;
    FWorldCommands::AddHierarchy(Source, Family);
    const TArray<MEntity> Objects = GetObjects(Family);
    const TResult<TArray<MEntity>> Made = FScene::CopyObjects(Objects, GetWorld(), *Context.Types, Context.Prefabs);
    ENGINE_RETURN_IF_ERROR(Made);
    for (const MEntity Entity : *Made)
    {
        FWorldCommands::RecordCreated(GetTransactions(), Entity, Context.Prefabs);
    }
    const MEntity Copy = (*Made)[0];
    Copy.SetName(Names.Take(Source.GetName()));
    Copy.SetParent(Source.GetParent());
    return Copy;
}

TResult<FCommandResult> MWorldCommandRunner::List(const MCommandArguments&)
{
    FCommandResult Result;
    FCommandTable& Table = Result.Table.Emplace();
    Table.Columns = {"Name", "Number", "Components", "Parent", "Folder", "Instance", "Id"};
    GetShownWorld().Each<FNameComponent>(
        [this, &Table](MEntity Entity, const FNameComponent&)
    {
        Table.Rows.Add(DescribeEntity(Entity));
    });
    Table.Rows.Sort([](const TArray<FString>& Left, const TArray<FString>& Right)
    {
        return Left[0] != Right[0] ? Left[0] < Right[0] : Left[1] < Right[1];
    });
    return Result;
}

TArray<FString> MWorldCommandRunner::DescribeEntity(MEntity Entity) const
{
    TArray<FString> Components;
    for (const FComponentPart& Part : Context.Types->GetParts(Entity))
    {
        if (Part.Type->Struct != &FReflection::GetStruct<FNameComponent>())
        {
            Components.Add(MComponentRegistry::GetDisplayName(Part));
        }
    }
    FString Instance;
    if (const FPrefabLinkComponent* const Link = Entity.FindComponent<FPrefabLinkComponent>())
    {
        Instance = Link->Path.IsEmpty() ? FString("prefab instance")
                                        : FString::Format("in {}", MPrefabLibrary::FindInstanceRoot(Entity).GetName());
    }
    return {FString(Entity.GetName()), FString::Format("#{}", Entity.GetNumber()), FString::Join(Components, ", "),
        Entity.GetParent().IsValid() ? FString(Entity.GetParent().GetName()) : FString(), FString(Entity.GetFolder()), Instance,
        Entity.GetId().IsValid() ? Entity.GetId().ToString() : FString()};
}

TResult<FCommandResult> MWorldCommandRunner::Show(const MCommandArguments& Arguments)
{
    const TResult<MEntity> Entity = GetShownEntity(Arguments);
    ENGINE_RETURN_IF_ERROR(Entity);
    return FCommandResult(
        FScene::WriteObject(*Entity, *Context.Types, Context.Prefabs).TrimStartAndEnd(), Entity->GetNumber());
}

TResult<FCommandResult> MWorldCommandRunner::References(const MCommandArguments& Arguments)
{
    const TResult<MEntity> Target = GetEntity(Arguments);
    ENGINE_RETURN_IF_ERROR(Target);
    if (!Target->GetId().IsValid())
    {
        return FCommandResult(
            FString::Format("'{}' has no id, so nothing can point at it.", Target->GetName()), Target->GetNumber());
    }

    // Every other authored entity's components, as they would be saved
    TArray<FString> Places;
    for (const MEntity Entity : GetWorld().GetAuthoredEntities())
    {
        if (Entity == *Target)
        {
            continue;
        }
        const TResult<TArray<FFoundId>> Found =
            FIdSearch::FindInObject(FScene::WriteObject(Entity, *Context.Types), EPropertyType::EntityRef, Context.Types);
        ENGINE_RETURN_IF_ERROR(Found);
        for (const FFoundId& Use : *Found)
        {
            if (Use.Id == Target->GetId().Guid)
            {
                Places.Add(FString::Format("{} ({})", Entity.GetName(), Use.Field));
            }
        }
    }
    const FString Message = Places.IsEmpty()
        ? FString::Format("Nothing points at '{}'.", Target->GetName())
        : FString::Format("'{}' is referenced by {}.", Target->GetName(), FString::Join(Places, ", "));
    return FCommandResult(Message, Target->GetNumber());
}

TResult<FCommandResult> MWorldCommandRunner::MoveToFolder(const MCommandArguments& Arguments)
{
    const TResult<TArray<MEntity>> Entities = GetEntities(Arguments);
    ENGINE_RETURN_IF_ERROR(Entities);
    const FString Target = Arguments.GetArgumentOr("folder", "").TrimStartAndEnd();
    for (const MEntity Entity : *Entities)
    {
        GetTransactions().Modify(Entity);
        Entity.SetFolder(Target);
    }
    const FStringView Noun = Entities->Num() == 1 ? "entity" : "entities";
    const FString Message = Target.IsEmpty() ? FString::Format("Took {} {} out of their folder.", Entities->Num(), Noun)
                                             : FString::Format("Moved {} {} to {}.", Entities->Num(), Noun, Target);
    return FCommandResult(Message, (*Entities)[0].GetNumber());
}

TResult<FCommandResult> MWorldCommandRunner::SetActive(const MCommandArguments& Arguments)
{
    const TResult<MEntity> Entity = GetEntity(Arguments);
    ENGINE_RETURN_IF_ERROR(Entity);
    const bool bActive = Arguments.IsOn("active");
    GetTransactions().Modify(*Entity);
    Entity->SetActive(bActive);
    return FCommandResult(
        FString::Format("Switched '{}' {}.", Entity->GetName(), bActive ? "on" : "off"), Entity->GetNumber());
}

TResult<FCommandResult> MWorldCommandRunner::RenameFolder(const MCommandArguments& Arguments)
{
    const FString& Folder = Arguments.GetArgument("folder");
    const FString Name = Arguments.GetArgument("name").TrimStartAndEnd();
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
    return FCommandResult(FString::Format("Renamed the folder {} to {}.", Folder, Name));
}

void MWorldCommandRunner::RegisterEntityCommands(MCommands& Commands, const TSharedPtr<MWorldCommandRunner>& Runner)
{
    const FAuthoringCommandContext& Context = Runner->Context;
    const FCommandInput Entity = FWorldCommands::GetEntityInput();
    const FCommandInput Entities = FWorldCommands::GetEntitiesInput();
    const FCommandInput Name = FCommandInput::MakeRequired("name", "text", "");

    FCommandDesc Create("entity.create", "Create Entity");
    Create.Category = "Entity";
    Create.Description = "Adds an entity with a transform to the world.";
    Create.Shortcut = "Ctrl Shift N";
    Create.Inputs = {
        FCommandInput::MakeOptional("name", "text",
            "Its name; a number follows when another entity has it. Without it, \"Entity\""),
        FCommandInput::MakeOptional("parent", "entity", "The entity it goes under"),
        FCommandInput::MakeOptional("location", "vector",
            "Where it goes, such as [0, 120, 0]. Without it, the middle of the view"),
    };
    FAuthoringCommands::RegisterEdit(Commands, MoveTemp(Create), Context,
        MCommands::Bind(Runner, &MWorldCommandRunner::Create));

    FCommandDesc Rename("entity.rename", "Rename Entity");
    Rename.Category = "Entity";
    Rename.Description = "Changes the name. The entity, and every reference to it, stay the same.";
    Rename.Inputs = {Entity, Name};
    FAuthoringCommands::RegisterEdit(Commands, MoveTemp(Rename), Context,
        MCommands::Bind(Runner, &MWorldCommandRunner::Rename));

    FCommandDesc Delete("entity.delete", "Delete");
    Delete.Category = "Entity";
    Delete.Description = "Removes entities and their children.";
    Delete.Shortcut = "Del";
    Delete.Inputs = {Entities};
    Delete.bDestructive = true;
    FAuthoringCommands::RegisterEdit(Commands, MoveTemp(Delete), Context,
        MCommands::Bind(Runner, &MWorldCommandRunner::Delete));

    FCommandDesc Duplicate("entity.duplicate", "Duplicate");
    Duplicate.Category = "Entity";
    Duplicate.Description = "Adds a copy of an entity and its children, with their registered components, under the same parent; "
        "with no entity named, a copy of each selected entity.";
    Duplicate.Shortcut = "Ctrl D";
    Duplicate.Inputs = {Entity, FWorldCommands::GetEntitiesInput()};
    FAuthoringCommands::RegisterEdit(Commands, MoveTemp(Duplicate), Context,
        MCommands::Bind(Runner, &MWorldCommandRunner::Duplicate));

    FCommandDesc List("entity.list", "List Entities");
    List.Category = "Entity";
    List.Description = "Lists the entities of the world that shows, which is the game's while it plays: name, number, components, "
        "parent, folder, prefab and id.";
    List.bReadsOnly = true;
    List.bAnswersList = true;
    List.Run = MCommands::Bind(Runner, &MWorldCommandRunner::List);
    Commands.Register(MoveTemp(List));

    FCommandDesc Show("entity.show", "Show Entity");
    Show.Category = "Entity";
    Show.Description = "Shows an entity as its object file would hold it: only the values that differ from the defaults. While the "
        "game plays, the entity of the game.";
    Show.bReadsOnly = true;
    Show.Inputs = {Entity};
    Show.Run = MCommands::Bind(Runner, &MWorldCommandRunner::Show);
    Commands.Register(MoveTemp(Show));

    FCommandDesc References("entity.references", "Show References");
    References.Category = "Entity";
    References.Description = "Lists the entities whose components point at an entity.";
    References.Shortcut = "Alt Shift R";
    References.bReadsOnly = true;
    References.Inputs = {Entity};
    References.Run = MCommands::Bind(Runner, &MWorldCommandRunner::References);
    Commands.Register(MoveTemp(References));

    RegisterClipboardCommands(Commands, Runner);

    FCommandDesc MoveToFolder("entity.move", "Move to Folder");
    MoveToFolder.Category = "Entity";
    MoveToFolder.Description = "Puts entities in an Outliner folder. Folders only organize the Outliner; they have no "
        "transform and are not part of the game.";
    MoveToFolder.Inputs = {
        Entities,
        FCommandInput::MakeOptional("folder", "text",
            "The folder, such as Enemies. Without it, the entities leave their folder"),
    };
    FAuthoringCommands::RegisterEdit(Commands, MoveTemp(MoveToFolder), Context,
        MCommands::Bind(Runner, &MWorldCommandRunner::MoveToFolder));

    FCommandDesc SetActive("entity.setActive", "Turn Entity On or Off");
    SetActive.Category = "Entity";
    SetActive.Description = "Off: not drawn, children too, behaviors stop.";
    SetActive.Inputs = {Entity, FCommandInput::MakeRequired("active", "bool", "")};
    FAuthoringCommands::RegisterEdit(Commands, MoveTemp(SetActive), Context,
        MCommands::Bind(Runner, &MWorldCommandRunner::SetActive));

    FCommandDesc RenameFolder("folder.rename", "Rename Folder");
    RenameFolder.Category = "Entity";
    RenameFolder.Description = "Renames an Outliner folder, for every entity in it.";
    RenameFolder.Inputs = {FCommandInput::MakeRequired("folder", "text", ""), Name};
    FAuthoringCommands::RegisterEdit(Commands, MoveTemp(RenameFolder), Context,
        MCommands::Bind(Runner, &MWorldCommandRunner::RenameFolder));
}
