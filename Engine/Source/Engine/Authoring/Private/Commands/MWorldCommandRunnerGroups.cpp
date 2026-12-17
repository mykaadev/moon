#include "Commands/MWorldCommandRunner.h"

#include "Commands/Library/FAuthoringCommands.h"
#include "Components/Data/Components.h"
#include "Prefabs/MPrefabLibrary.h"

TArray<MEntity> MWorldCommandRunner::GetRoots(TArrayView<const MEntity> Entities)
{
    TArray<MEntity> Roots;
    for (const MEntity Entity : Entities)
    {
        MEntity Above = Entity.GetParent();
        while (Above.IsValid() && !Entities.Contains(Above))
        {
            Above = Above.GetParent();
        }
        if (!Above.IsValid())
        {
            Roots.Add(Entity);
        }
    }
    return Roots;
}

TResult<void> MWorldCommandRunner::CheckCanMove(MEntity Entity)
{
    // An instance's inner entities stand where their prefab puts them
    const FPrefabLinkComponent* const Link = Entity.FindComponent<FPrefabLinkComponent>();
    if (Link != nullptr && !Link->Path.IsEmpty())
    {
        return MakeError("'{}' is part of the instance '{}': unpack it first with prefab.unpack.", Entity.GetName(),
            MPrefabLibrary::FindInstanceRoot(Entity).GetName());
    }
    if (Entity.HasComponent<FGeneratedComponent>())
    {
        return MakeError("'{}' was made by a subsystem or tool, which places it.", Entity.GetName());
    }
    return {};
}

void MWorldCommandRunner::MoveUnder(MEntity Entity, MEntity Parent)
{
    const FTransform World = Entity.ComputeWorldTransform();
    Entity.SetParent(Parent);
    if (Entity.HasComponent<FTransformComponent>())
    {
        Entity.EditComponent<FTransformComponent>().Local =
            Parent.IsValid() ? World.GetRelativeTo(Parent.ComputeWorldTransform()) : World;
    }
}

TResult<FCommandResult> MWorldCommandRunner::Group(const MCommandArguments& Arguments)
{
    const TResult<TArray<MEntity>> Entities = GetEntities(Arguments);
    ENGINE_RETURN_IF_ERROR(Entities);
    const TArray<MEntity> Roots = GetRoots(*Entities);
    for (const MEntity Root : Roots)
    {
        ENGINE_RETURN_IF_ERROR(CheckCanMove(Root));
    }
    for (const MEntity Root : Roots)
    {
        GetTransactions().Modify(Root);
    }

    // The group stands at the first one's place, beside it
    const MEntity First = Roots[0];
    const MEntity Parent = First.GetParent();
    const FTransform Place = FTransform(First.ComputeWorldTransform().Location, FQuat::Identity(), FVector::One());
    const MEntity Group = MakeEntity(
        "Group", Parent.IsValid() ? Place.GetRelativeTo(Parent.ComputeWorldTransform()) : Place, Parent);
    Group.SetFolder(First.GetFolder());
    for (const MEntity Root : Roots)
    {
        MoveUnder(Root, Group);
        Root.SetFolder("");
    }
    GetWorld().RefreshTransforms();
    FWorldCommands::Select(Context.Select, Group);
    return FCommandResult(
        FString::Format("Grouped {} under '{}'.", FString::FormatCount(Roots.Num(), "entity", "entities"), Group.GetName()), Group.GetNumber());
}

TResult<FCommandResult> MWorldCommandRunner::Ungroup(const MCommandArguments& Arguments)
{
    const TResult<MEntity> Found = GetEntity(Arguments);
    ENGINE_RETURN_IF_ERROR(Found);
    const MEntity Group = *Found;
    ENGINE_RETURN_IF_ERROR(CheckCanMove(Group));
    const TArray<MEntity> Children = Group.GetChildren();
    if (Children.IsEmpty())
    {
        return MakeError("'{}' has no children to ungroup.", Group.GetName());
    }

    // Only an entity that does nothing else goes away
    for (const FComponentPart& Part : Context.Types->GetParts(Group))
    {
        if (Part.Type->Struct != &FReflection::GetStruct<FNameComponent>()
            && Part.Type->Struct != &FReflection::GetStruct<FTransformComponent>())
        {
            return MakeError("'{}' has a {} of its own, so it is not only a group.", Group.GetName(), Part.Type->Struct->DisplayName);
        }
    }
    const FString Name(Group.GetName());
    const FString Folder(Group.GetFolder());
    for (const MEntity Child : Children)
    {
        ENGINE_RETURN_IF_ERROR(CheckCanMove(Child));
    }
    GetTransactions().Modify(Group);
    for (const MEntity Child : Children)
    {
        GetTransactions().Modify(Child);
    }
    for (const MEntity Child : Children)
    {
        MoveUnder(Child, Group.GetParent());
        Child.SetFolder(Folder);
    }
    Group.Destroy();
    GetWorld().RefreshTransforms();
    SelectMade(Children);
    return FCommandResult(FString::Format("Ungrouped '{}'.", Name), Children.Last().GetNumber());
}

void MWorldCommandRunner::RegisterGroupCommands(MCommands& Commands, const TSharedPtr<MWorldCommandRunner>& Runner)
{
    const FAuthoringCommandContext& Context = Runner->Context;

    FCommandDesc Group("entity.group", "Group");
    Group.Category = "Entity";
    Group.Description = "Puts entities under a new entity at the first one's place, so they move as one. They stay where they are.";
    Group.Shortcut = "Ctrl G";
    Group.Inputs = {FWorldCommands::GetEntitiesInput()};
    FAuthoringCommands::RegisterEdit(Commands, MoveTemp(Group), Context,
        MCommands::Bind(Runner, &MWorldCommandRunner::Group));

    FCommandDesc Ungroup("entity.ungroup", "Ungroup");
    Ungroup.Category = "Entity";
    Ungroup.Description = "Takes the children of a group out of it, and removes the group. They stay where they are.";
    Ungroup.Shortcut = "Ctrl Shift G";
    Ungroup.Inputs = {FWorldCommands::GetEntityInput()};
    FAuthoringCommands::RegisterEdit(Commands, MoveTemp(Ungroup), Context,
        MCommands::Bind(Runner, &MWorldCommandRunner::Ungroup));
}
