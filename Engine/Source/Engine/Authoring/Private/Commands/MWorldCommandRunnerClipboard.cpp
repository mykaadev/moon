#include "Commands/MWorldCommandRunner.h"

#include "Commands/Library/FAuthoringCommands.h"
#include "Commands/Library/FIdSearch.h"
#include "Commands/MFreeNames.h"
#include "Commands/MPrefabCommandRunner.h"
#include "Components/Data/Components.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Scenes/Library/FScene.h"

TResult<FCommandResult> MWorldCommandRunner::Copy(const MCommandArguments& Arguments)
{
    const TResult<TArray<MEntity>> Entities = GetEntities(Arguments);
    ENGINE_RETURN_IF_ERROR(Entities);

    // Each entity and the entities under it, once each, as object text
    TArray<MEntity> Copied;
    for (const MEntity Root : *Entities)
    {
        FWorldCommands::AddHierarchy(Root, Copied);
    }
    TArray<FString> Texts;
    for (const MEntity Entity : GetObjects(Copied))
    {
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
    return FCommandResult(FString::Format("Copied {} {}.", Copied.Num(), Copied.Num() == 1 ? "entity" : "entities"));
}

TArray<MEntity> MWorldCommandRunner::GetObjects(TArrayView<const MEntity> Entities)
{
    // An instance is its root's object; entities copied without their root are copied plain
    TArray<MEntity> Objects;
    for (const MEntity Entity : Entities)
    {
        if (MPrefabLibrary::IsSavedAsObject(Entity) || !Entities.Contains(MPrefabLibrary::FindInstanceRoot(Entity)))
        {
            Objects.Add(Entity);
        }
    }
    return Objects;
}

TResult<FCommandResult> MWorldCommandRunner::Cut(const MCommandArguments& Arguments)
{
    ENGINE_RETURN_IF_ERROR(Copy(Arguments));
    return Delete(Arguments);
}

TResult<FCommandResult> MWorldCommandRunner::Paste(const MCommandArguments& Arguments)
{
    const FString Text = Context.GetClipboard ? Context.GetClipboard() : Clipboard;
    if (!Text.StartsWith(ClipboardHeader))
    {
        return MakeError("The clipboard holds no entities: copy some with edit.copy first.");
    }
    const TResult<MEntity> Parent = FWorldCommands::GetOptionalEntity(GetWorld(), Arguments, "parent");
    ENGINE_RETURN_IF_ERROR(Parent);

    // New ids for all objects and instance entities, with references between them kept
    const TArray<FString> Texts = FString(Text.View().Mid(ClipboardHeader.Len())).Split(ObjectSeparator, true);
    ENGINE_RETURN_IF_ERROR(CheckCanHold(Texts));
    const TResult<TArray<MEntity>> Made = FScene::ReadObjectsAsNew(GetWorld(), *Context.Types, Texts, Context.Prefabs);
    ENGINE_RETURN_IF_ERROR(Made);

    // The pasted roots go under --parent, or stay beside the originals, with names of their own
    TArray<MEntity> Roots;
    int32 Count = 0;
    MFreeNames Names(GetWorld());
    for (const MEntity Entity : *Made)
    {
        Count += FWorldCommands::RecordCreated(GetTransactions(), Entity, Context.Prefabs);
        if (Entity.GetParent().IsValid() && Made->Contains(Entity.GetParent()))
        {
            continue;
        }
        Roots.Add(Entity);
        Names.Rename(Entity);
        if (Parent->IsValid())
        {
            Entity.SetParent(*Parent);
            Entity.SetFolder("");
        }
    }
    StepAside(*Made, Roots);
    GetWorld().RefreshTransforms();
    SelectMade(Roots);
    return FCommandResult(
        FString::Format("Pasted {} {}.", Count, Count == 1 ? "entity" : "entities"), Roots.Last().GetNumber());
}

TResult<void> MWorldCommandRunner::CheckCanHold(TArrayView<const FString> Objects) const
{
    // Each prefab once, as many copies may be of one
    TArray<FAssetId> Placed;
    for (const FString& Object : Objects)
    {
        const TResult<TArray<FFoundId>> Ids = FIdSearch::FindInObject(Object, EPropertyType::AssetId, Context.Types);
        if (Ids.IsError())
        {
            // The read that follows says what is wrong with the text
            continue;
        }
        for (const FFoundId& Found : *Ids)
        {
            if (Found.Field == "Prefab")
            {
                Placed.AddUnique(FAssetId(Found.Id));
            }
        }
    }
    for (const FAssetId Prefab : Placed)
    {
        ENGINE_RETURN_IF_ERROR(MPrefabCommandRunner::CheckCanHold(Context, GetWorld(), Prefab));
    }
    return {};
}

void MWorldCommandRunner::StepAside(TArrayView<const MEntity> Made, TArrayView<const MEntity> Roots) const
{
    // Where every other entity stands
    TArray<FVector> Taken;
    GetWorld().Each<FTransformComponent>([&Taken, &Made](MEntity Entity, const FTransformComponent&)
    {
        if (!Made.Contains(Entity))
        {
            Taken.Add(Entity.ComputeWorldTransform().Location);
        }
    });

    // Roots keep their relative places and step together, each step leaving a place behind
    TArray<FTransform> Places;
    for (const MEntity Root : Roots)
    {
        Places.Add(Root.ComputeWorldTransform());
    }
    const auto IsTaken = [&](const FVector& Offset)
    {
        for (int32 Index = 0; Index < Roots.Num(); ++Index)
        {
            const FVector Place = Places[Index].Location + Offset;
            const bool bTaken = Roots[Index].HasComponent<FTransformComponent>()
                && Taken.FindByPredicate([&Place](const FVector& Other)
            {
                return (Other - Place).LengthSquared() < SamePlace * SamePlace;
            }) != nullptr;
            if (bTaken)
            {
                return true;
            }
        }
        return false;
    };
    FVector Offset;
    while (IsTaken(Offset))
    {
        Offset.Y += PasteStep;
    }
    if (Offset.Y == 0.0f)
    {
        return;
    }
    for (int32 Index = 0; Index < Roots.Num(); ++Index)
    {
        if (Roots[Index].HasComponent<FTransformComponent>())
        {
            Roots[Index].SetWorldPlace(Places[Index].Location + Offset, Places[Index].Rotation);
        }
    }
}

void MWorldCommandRunner::RegisterClipboardCommands(MCommands& Commands, const TSharedPtr<MWorldCommandRunner>& Runner)
{
    FCommandDesc Copy("edit.copy", "Copy");
    Copy.Category = "Edit";
    Copy.Description = "Puts entities and their children on the clipboard, as the text of their objects.";
    Copy.Shortcut = "Ctrl C";
    Copy.Inputs = {FWorldCommands::GetEntitiesInput()};
    Copy.Run = MCommands::Bind(Runner, &MWorldCommandRunner::Copy);
    Commands.Register(MoveTemp(Copy));

    FCommandDesc Cut("edit.cut", "Cut");
    Cut.Category = "Edit";
    Cut.Description = "Puts entities and their children on the clipboard, and removes them.";
    Cut.Shortcut = "Ctrl X";
    Cut.Inputs = {FWorldCommands::GetEntitiesInput()};
    FAuthoringCommands::RegisterEdit(Commands, MoveTemp(Cut), Runner->Context,
        MCommands::Bind(Runner, &MWorldCommandRunner::Cut));

    FCommandDesc Paste("edit.paste", "Paste");
    Paste.Category = "Edit";
    Paste.Description = "Makes the copied entities again, with new ids, where they were or beside what stands there, or under a chosen parent.";
    Paste.Shortcut = "Ctrl V";
    Paste.Inputs = {FCommandInput::MakeOptional("parent", "entity", "The entity to paste under")};
    FAuthoringCommands::RegisterEdit(Commands, MoveTemp(Paste), Runner->Context,
        MCommands::Bind(Runner, &MWorldCommandRunner::Paste));
}
