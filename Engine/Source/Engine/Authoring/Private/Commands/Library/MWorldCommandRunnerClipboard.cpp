#include "Commands/Library/MWorldCommandRunner.h"

#include "Commands/Library/FWorldCommands.h"
#include "Components/Data/Components.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Scenes/Library/FScene.h"

TResult<FCommandResult> MWorldCommandRunner::Copy(const MCommandArguments& Arguments) const
{
    const TResult<TArray<MEntity>> Entities = GetEntities(Arguments);
    if (Entities.IsError())
    {
        return Entities.GetError();
    }

    // Each entity and the entities under it, once each, as object text
    TArray<MEntity> Copied;
    for (const MEntity Root : *Entities)
    {
        AddWithChildren(Root, Copied);
    }
    // An instance is its root's object, which brings the rest of the instance; an entity copied without its
    // instance's root is copied plain
    TArray<FString> Texts;
    for (const MEntity Entity : Copied)
    {
        if (!MPrefabLibrary::IsSavedAsObject(Entity) && Copied.Contains(MPrefabLibrary::FindInstanceRoot(Entity)))
        {
            continue;
        }
        if (!Entity.GetId().IsValid())
        {
            Entity.SetId(FEntityId::New());
        }
        Texts.Add(FScene::WriteObject(Entity, *Context.Types, Context.Prefabs));
    }
    const FString Text = FString::Format("{}\n{}", ClipboardHeader, FString::Join(Texts, ObjectSeparator));
    if (Context.SetClipboard)
    {
        Context.SetClipboard(Text);
    }
    Clipboard = Text;
    return FCommandResult{
        .Message = FString::Format("Copied {} {}.", Copied.Num(), Copied.Num() == 1 ? "entity" : "entities")};
}

TResult<FCommandResult> MWorldCommandRunner::Paste(const MCommandArguments& Arguments) const
{
    const FString Text = Context.GetClipboard ? Context.GetClipboard() : Clipboard;
    if (!Text.StartsWith(ClipboardHeader))
    {
        return MakeError("The clipboard holds no entities: copy some with edit.copy first.");
    }
    const TResult<MEntity> Parent = GetOptionalEntity(Arguments, "parent");
    if (Parent.IsError())
    {
        return Parent.GetError();
    }

    // New ids for every object and every instance's entities, also where the objects name each other, such as a
    // child's parent
    const TArray<FString> Texts = FString(Text.View().Mid(ClipboardHeader.Len())).Split(ObjectSeparator, true);
    const TResult<TArray<MEntity>> Made = FScene::ReadObjectsAsNew(GetWorld(), *Context.Types, Texts, Context.Prefabs);
    if (Made.IsError())
    {
        return Made.GetError();
    }

    // The pasted roots go under --parent, or stay beside the originals, with names of their own
    MEntity First;
    int32 Count = 0;
    for (const MEntity Entity : *Made)
    {
        Count += RecordCreated(Entity);
        if (Entity.GetParent().IsValid() && Made->Contains(Entity.GetParent()))
        {
            continue;
        }
        First = First.IsValid() ? First : Entity;
        const FString Base(Entity.GetName());
        Entity.Edit<FNameComponent>().Name.Clear();
        Entity.Edit<FNameComponent>().Name = FWorldCommands::MakeUniqueName(GetWorld(), Base);
        if (Parent->IsValid())
        {
            Entity.SetParent(*Parent);
            Entity.SetFolder("");
        }
    }
    GetWorld().RefreshTransforms();
    Select(First);
    return FCommandResult{
        .Message = FString::Format("Pasted {} {}.", Count, Count == 1 ? "entity" : "entities"), .Entity = First};
}

void MWorldCommandRunner::AddWithChildren(MEntity Entity, TArray<MEntity>& List) const
{
    if (List.Contains(Entity))
    {
        return;
    }
    List.Add(Entity);
    for (const MEntity Child : GetWorld().GetAuthoredEntities())
    {
        if (Child.GetParent() == Entity)
        {
            AddWithChildren(Child, List);
        }
    }
}

void MWorldCommandRunner::RegisterClipboardCommands(MCommands& Commands, const TSharedPtr<MWorldCommandRunner>& Runner)
{
    Commands.Register({.Id = "edit.copy",
        .Title = "Copy",
        .Category = "Edit",
        .Description = "Puts entities and their children on the clipboard, as the text of their objects.",
        .Shortcut = "Ctrl C",
        .Inputs = {{.Name = "entities",
            .Type = "names",
            .Description = "Names or numbers, separated by commas; left out, the selection"}},
        .Run = MCommands::Bind(Runner, &MWorldCommandRunner::Copy)});
    Commands.Register({.Id = "edit.paste",
        .Title = "Paste",
        .Category = "Edit",
        .Description = "Makes the copied entities again, with new ids, beside the originals or under --parent.",
        .Shortcut = "Ctrl V",
        .Inputs = {{.Name = "parent", .Type = "entity", .Description = "The entity to paste under"}},
        .bUndoable = true,
        .CanRun = Runner->Context.CanEdit,
        .Run = MCommands::Bind(Runner, &MWorldCommandRunner::Paste)});
}
