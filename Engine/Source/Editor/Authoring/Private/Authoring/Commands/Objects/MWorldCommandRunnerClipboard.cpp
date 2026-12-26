#include "Authoring/Commands/Objects/MWorldCommandRunner.h"

#include "Authoring/Commands/Libraries/LAuthoringCommandsLibrary.h"
#include "Authoring/Commands/Libraries/LIdSearchLibrary.h"
#include "Authoring/Commands/Objects/MFreeNames.h"
#include "Authoring/Commands/Objects/MPrefabCommandRunner.h"
#include "World/Components/CStaticMeshComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Prefabs/Subsystems/SPrefabLibrarySubsystem.h"
#include "World/Scenes/Libraries/LSceneLibrary.h"

TResult<FCommandResult> MWorldCommandRunner::Copy(const FCommandArguments& Arguments)
{
    const TResult<TArray<FEntity>> Entities = GetEntities(Arguments);
    ENGINE_RETURN_IF_ERROR(Entities);

    // Each entity and the entities under it, once each, as object text
    TArray<FEntity> Copied;
    for (const FEntity Root : *Entities)
    {
        LWorldCommandsLibrary::AddHierarchy(Root, Copied);
    }
    TArray<FString> Texts;
    for (const FEntity Entity : GetObjects(Copied))
    {
        if (!Entity.GetId().IsValid())
        {
            Entity.SetId(FEntityId::New());
        }
        Texts.Add(LSceneLibrary::WriteObject(Entity, *Context.Types, Context.Prefabs));
    }
    const FString Text = FString::Format("{}\n{}", ClipboardHeader, FString::Join(Texts, ObjectSeparator));
    if (Context.SetClipboard)
    {
        Context.SetClipboard(Text);
    }
    Clipboard = Text;
    return FCommandResult(FString::Format("Copied {} {}.", Copied.Num(), Copied.Num() == 1 ? "entity" : "entities"));
}

TArray<FEntity> MWorldCommandRunner::GetObjects(TArrayView<const FEntity> Entities)
{
    // An instance is its root's object; entities copied without their root are copied plain
    TArray<FEntity> Objects;
    for (const FEntity Entity : Entities)
    {
        if (SPrefabLibrarySubsystem::IsSavedAsObject(Entity) || !Entities.Contains(SPrefabLibrarySubsystem::FindInstanceRoot(Entity)))
        {
            Objects.Add(Entity);
        }
    }
    return Objects;
}

TResult<FCommandResult> MWorldCommandRunner::Cut(const FCommandArguments& Arguments)
{
    ENGINE_RETURN_IF_ERROR(Copy(Arguments));
    return Delete(Arguments);
}

TResult<FCommandResult> MWorldCommandRunner::Paste(const FCommandArguments& Arguments)
{
    const FString Text = Context.GetClipboard ? Context.GetClipboard() : Clipboard;
    if (!Text.StartsWith(ClipboardHeader))
    {
        return MakeError("The clipboard holds no entities: copy some with edit.copy first.");
    }
    const TResult<FEntity> Parent = LWorldCommandsLibrary::GetOptionalEntity(GetWorld(), Arguments, "parent");
    ENGINE_RETURN_IF_ERROR(Parent);

    // New ids for all objects and instance entities, with references between them kept
    const TArray<FString> Texts = FString(Text.View().Mid(ClipboardHeader.Len())).Split(ObjectSeparator, true);
    ENGINE_RETURN_IF_ERROR(CheckCanHold(Texts));
    const TResult<TArray<FEntity>> Made = LSceneLibrary::ReadObjectsAsNew(GetWorld(), *Context.Types, Texts, Context.Prefabs);
    ENGINE_RETURN_IF_ERROR(Made);

    // The pasted roots go under --parent, or stay beside the originals, with names of their own
    TArray<FEntity> Roots;
    int32 Count = 0;
    MFreeNames Names(GetWorld());
    for (const FEntity Entity : *Made)
    {
        Count += LWorldCommandsLibrary::RecordCreated(GetTransactions(), Entity, Context.Prefabs);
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
        const TResult<TArray<FFoundId>> Ids = LIdSearchLibrary::FindInObject(Object, EPropertyType::AssetId, Context.Types);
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

void MWorldCommandRunner::StepAside(TArrayView<const FEntity> Made, TArrayView<const FEntity> Roots) const
{
    // Where every other entity stands
    TArray<FVector> Taken;
    GetWorld().Each<CTransformComponent>([&Taken, &Made](FEntity Entity, const CTransformComponent&)
    {
        if (!Made.Contains(Entity))
        {
            Taken.Add(Entity.ComputeWorldTransform().Location);
        }
    });

    // Roots keep their relative places and step together, each step leaving a place behind
    TArray<FTransform> Places;
    for (const FEntity Root : Roots)
    {
        Places.Add(Root.ComputeWorldTransform());
    }
    const auto IsTaken = [&](const FVector& Offset)
    {
        for (int32 Index = 0; Index < Roots.Num(); ++Index)
        {
            const FVector Place = Places[Index].Location + Offset;
            const bool bTaken = Roots[Index].HasComponent<CTransformComponent>()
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
        if (Roots[Index].HasComponent<CTransformComponent>())
        {
            Roots[Index].SetWorldPlace(Places[Index].Location + Offset, Places[Index].Rotation);
        }
    }
}

void MWorldCommandRunner::RegisterClipboardCommands(MCommandRegistry& Commands, const TSharedPtr<MWorldCommandRunner>& Runner)
{
    FCommandDesc Copy("edit.copy", "Copy");
    Copy.Category = "Edit";
    Copy.Description = "Puts entities and their children on the clipboard, as the text of their objects.";
    Copy.Shortcut = "Ctrl C";
    Copy.Inputs = {LWorldCommandsLibrary::GetEntitiesInput()};
    Copy.Run = MCommandRegistry::Bind(Runner, &MWorldCommandRunner::Copy);
    Commands.Register(MoveTemp(Copy));

    FCommandDesc Cut("edit.cut", "Cut");
    Cut.Category = "Edit";
    Cut.Description = "Puts entities and their children on the clipboard, and removes them.";
    Cut.Shortcut = "Ctrl X";
    Cut.Inputs = {LWorldCommandsLibrary::GetEntitiesInput()};
    LAuthoringCommandsLibrary::RegisterEdit(Commands, MoveTemp(Cut), Runner->Context,
        MCommandRegistry::Bind(Runner, &MWorldCommandRunner::Cut));

    FCommandDesc Paste("edit.paste", "Paste");
    Paste.Category = "Edit";
    Paste.Description = "Makes the copied entities again, with new ids, where they were or beside what stands there, or under a chosen parent.";
    Paste.Shortcut = "Ctrl V";
    Paste.Inputs = {FCommandInput::MakeOptional("parent", "entity", "The entity to paste under")};
    LAuthoringCommandsLibrary::RegisterEdit(Commands, MoveTemp(Paste), Runner->Context,
        MCommandRegistry::Bind(Runner, &MWorldCommandRunner::Paste));
}
