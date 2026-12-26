#include "Authoring/Commands/Objects/MWorldCommandRunner.h"

#include "Authoring/Commands/Libraries/LAuthoringCommandsLibrary.h"
#include "World/Components/CGeneratedComponent.h"
#include "World/Components/CNameComponent.h"
#include "World/Components/CPrefabLinkComponent.h"
#include "World/Components/CStaticMeshComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Prefabs/Subsystems/SPrefabLibrarySubsystem.h"

TArray<FEntity> MWorldCommandRunner::GetRoots(TArrayView<const FEntity> Entities)
{
    TArray<FEntity> Roots;
    for (const FEntity Entity : Entities)
    {
        FEntity Above = Entity.GetParent();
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

TResult<void> MWorldCommandRunner::CheckCanMove(FEntity Entity)
{
    // An instance's inner entities stand where their prefab puts them
    const CPrefabLinkComponent* const Link = Entity.FindComponent<CPrefabLinkComponent>();
    if (Link != nullptr && !Link->Path.IsEmpty())
    {
        return MakeError("'{}' is part of the instance '{}': unpack it first with prefab.unpack.", Entity.GetName(),
            SPrefabLibrarySubsystem::FindInstanceRoot(Entity).GetName());
    }
    if (Entity.HasComponent<CGeneratedComponent>())
    {
        return MakeError("'{}' was made by a subsystem or tool, which places it.", Entity.GetName());
    }
    return {};
}

void MWorldCommandRunner::MoveUnder(FEntity Entity, FEntity Parent)
{
    const FTransform World = Entity.ComputeWorldTransform();
    Entity.SetParent(Parent);
    if (Entity.HasComponent<CTransformComponent>())
    {
        Entity.EditComponent<CTransformComponent>().Local =
            Entity.HasSpace() ? World.GetRelativeTo(Entity.ComputeSpace()) : World;
    }
}

TResult<FCommandResult> MWorldCommandRunner::Group(const FCommandArguments& Arguments)
{
    const TResult<TArray<FEntity>> Entities = GetEntities(Arguments);
    ENGINE_RETURN_IF_ERROR(Entities);
    const TArray<FEntity> Roots = GetRoots(*Entities);
    for (const FEntity Root : Roots)
    {
        ENGINE_RETURN_IF_ERROR(CheckCanMove(Root));
    }
    for (const FEntity Root : Roots)
    {
        GetTransactions().Modify(Root);
    }

    // The group stands at the first one's place, beside it
    const FEntity First = Roots[0];
    const FEntity Parent = First.GetParent();
    const FTransform Place = FTransform(First.ComputeWorldTransform().Location, FQuat::Identity(), FVector::One());
    const FEntity Group = MakeEntity(
        "Group", Parent.IsValid() ? Place.GetRelativeTo(Parent.ComputeWorldTransform()) : Place, Parent);
    Group.SetFolder(First.GetFolder());
    for (const FEntity Root : Roots)
    {
        MoveUnder(Root, Group);
        Root.SetFolder("");
    }
    GetWorld().RefreshTransforms();
    LWorldCommandsLibrary::Select(Context.Select, Group);
    return FCommandResult(
        FString::Format("Grouped {} under '{}'.", FString::FormatCount(Roots.Num(), "entity", "entities"), Group.GetName()), Group.GetNumber());
}

TResult<FCommandResult> MWorldCommandRunner::Ungroup(const FCommandArguments& Arguments)
{
    const TResult<FEntity> Found = GetEntity(Arguments);
    ENGINE_RETURN_IF_ERROR(Found);
    const FEntity Group = *Found;
    ENGINE_RETURN_IF_ERROR(CheckCanMove(Group));
    const TArray<FEntity> Children = Group.GetChildren();
    if (Children.IsEmpty())
    {
        return MakeError("'{}' has no children to ungroup.", Group.GetName());
    }

    // Only an entity that does nothing else goes away
    for (const FComponentPart& Part : Context.Types->GetParts(Group))
    {
        if (Part.Type->Struct != &LReflectionLibrary::GetStruct<CNameComponent>()
            && Part.Type->Struct != &LReflectionLibrary::GetStruct<CTransformComponent>())
        {
            return MakeError("'{}' has a {} of its own, so it is not only a group.", Group.GetName(), Part.Type->Struct->DisplayName);
        }
    }
    const FString Name(Group.GetName());
    const FString Folder(Group.GetFolder());
    for (const FEntity Child : Children)
    {
        ENGINE_RETURN_IF_ERROR(CheckCanMove(Child));
    }
    GetTransactions().Modify(Group);
    for (const FEntity Child : Children)
    {
        GetTransactions().Modify(Child);
    }
    for (const FEntity Child : Children)
    {
        MoveUnder(Child, Group.GetParent());
        Child.SetFolder(Folder);
    }
    Group.Destroy();
    GetWorld().RefreshTransforms();
    SelectMade(Children);
    return FCommandResult(FString::Format("Ungrouped '{}'.", Name), Children.Last().GetNumber());
}

void MWorldCommandRunner::RegisterGroupCommands(MCommandRegistry& Commands, const TSharedPtr<MWorldCommandRunner>& Runner)
{
    const FAuthoringCommandContext& Context = Runner->Context;

    FCommandDesc Group("entity.group", "Group");
    Group.Category = "Entity";
    Group.Description = "Puts entities under a new entity at the first one's place, so they move as one. They stay where they are.";
    Group.Shortcut = "Ctrl G";
    Group.Inputs = {LWorldCommandsLibrary::GetEntitiesInput()};
    LAuthoringCommandsLibrary::RegisterEdit(Commands, MoveTemp(Group), Context,
        MCommandRegistry::Bind(Runner, &MWorldCommandRunner::Group));

    FCommandDesc Ungroup("entity.ungroup", "Ungroup");
    Ungroup.Category = "Entity";
    Ungroup.Description = "Takes the children of a group out of it, and removes the group. They stay where they are.";
    Ungroup.Shortcut = "Ctrl Shift G";
    Ungroup.Inputs = {LWorldCommandsLibrary::GetEntityInput()};
    LAuthoringCommandsLibrary::RegisterEdit(Commands, MoveTemp(Ungroup), Context,
        MCommandRegistry::Bind(Runner, &MWorldCommandRunner::Ungroup));
}
