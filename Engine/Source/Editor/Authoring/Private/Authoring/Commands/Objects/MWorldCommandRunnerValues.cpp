#include "Authoring/Commands/Objects/MWorldCommandRunner.h"

#include "Authoring/Commands/Libraries/LAuthoringCommandsLibrary.h"
#include "Core/Reflection/Libraries/LPropertyTextLibrary.h"
#include "World/Components/CBehaviorListComponent.h"
#include "World/Components/CPrefabLinkComponent.h"
#include "World/Components/CStaticMeshComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Prefabs/Objects/MPrefabValues.h"
#include "World/Prefabs/Subsystems/SPrefabLibrarySubsystem.h"

TResult<FComponentPart> MWorldCommandRunner::GetPart(FEntity Entity, const FCommandArguments& Arguments) const
{
    const FString& Name = Arguments.GetArgument("component");
    const TOptional<FComponentPart> Part = Context.Types->FindPart(Entity, Name);
    if (!Part.IsSet())
    {
        return MakeError("'{}' has no {} component.", Entity.GetName(), Name);
    }
    return Part.GetValue();
}

FCommandResult MWorldCommandRunner::FinishValues(FEntity Entity, FStringView Message) const
{
    Entity.MarkChanged();
    MComponentRegistry::ValidateBehaviors(Entity);
    GetWorld().RefreshTransforms();
    return FCommandResult(FString(Message), Entity.GetNumber());
}

TResult<FCommandResult> MWorldCommandRunner::CopyValues(const FCommandArguments& Arguments)
{
    const TResult<FEntity> Entity = GetEntity(Arguments);
    ENGINE_RETURN_IF_ERROR(Entity);
    const TResult<FComponentPart> Part = GetPart(*Entity, Arguments);
    ENGINE_RETURN_IF_ERROR(Part);
    const FStructInfo& Struct = *Part->Type->Struct;
    Clipboard = FString::Format("{}{}\n{}", LWorldCommandsLibrary::ValuesHeader, Struct.Name, LPropertyTextLibrary::Write(Struct, Part->Object));
    if (Context.SetClipboard)
    {
        Context.SetClipboard(Clipboard);
    }
    return FCommandResult(FString::Format("Copied {} of '{}'.", Struct.DisplayName, Entity->GetName()));
}

TResult<FCommandResult> MWorldCommandRunner::PasteValues(const FCommandArguments& Arguments)
{
    const TResult<FEntity> Entity = GetEntity(Arguments);
    ENGINE_RETURN_IF_ERROR(Entity);
    const TResult<FComponentPart> Part = GetPart(*Entity, Arguments);
    ENGINE_RETURN_IF_ERROR(Part);
    const FStructInfo& Struct = *Part->Type->Struct;
    const FString Text = Context.GetClipboard ? Context.GetClipboard() : Clipboard;
    const FString Copied = LWorldCommandsLibrary::GetCopiedComponent(Text);
    if (Copied != Struct.Name)
    {
        return MakeError("Copy a {} first.", Struct.DisplayName);
    }
    GetTransactions().Modify(*Entity);
    ENGINE_RETURN_IF_ERROR(LPropertyTextLibrary::ReadOverDefaults(Struct, Part->Object, Text.View().Mid(LWorldCommandsLibrary::ValuesHeader.Len() + Copied.Len())));
    return FinishValues(*Entity, FString::Format("Pasted the values into {} of '{}'.", Struct.DisplayName, Entity->GetName()));
}

TResult<FCommandResult> MWorldCommandRunner::ResetValues(const FCommandArguments& Arguments)
{
    const TResult<FEntity> Entity = GetEntity(Arguments);
    ENGINE_RETURN_IF_ERROR(Entity);
    const TResult<FComponentPart> Part = GetPart(*Entity, Arguments);
    ENGINE_RETURN_IF_ERROR(Part);
    const FStructInfo& Struct = *Part->Type->Struct;

    // An instance goes back to its prefab's values; a root's place is its own
    const CPrefabLinkComponent* const Link = Entity->FindComponent<CPrefabLinkComponent>();
    const bool bOwnPlace = Link != nullptr && Link->Path.IsEmpty() && &Struct == &LReflectionLibrary::GetStruct<CTransformComponent>();
    const TUniquePtr<MPrefabValues> Values = Link != nullptr && Context.Prefabs != nullptr && !bOwnPlace
        ? MakeUnique<MPrefabValues>(*Context.Prefabs, *Context.Types)
        : TUniquePtr<MPrefabValues>();
    const FEntity Base = Values ? Values->Find(*Link) : FEntity();
    const TOptional<FComponentPart> From = Base.IsValid() ? Context.Types->FindPart(Base, Part->Key) : TOptional<FComponentPart>();
    GetTransactions().Modify(*Entity);
    for (const FPropertyInfo& Property : Struct.Properties)
    {
        if (!Property.bEditable)
        {
            continue;
        }
        if (From.IsSet())
        {
            LReflectionLibrary::Copy(Property, Part->Object, From->Object);
        }
        else
        {
            LReflectionLibrary::ResetToDefault(Struct, Property, Part->Object);
        }
    }
    return FinishValues(*Entity,
        FString::Format("Reset {} of '{}' to {}.", Struct.DisplayName, Entity->GetName(), From.IsSet() ? "its prefab" : "its defaults"));
}

TResult<FCommandResult> MWorldCommandRunner::MoveBehavior(const FCommandArguments& Arguments)
{
    const TResult<FEntity> Entity = GetEntity(Arguments);
    ENGINE_RETURN_IF_ERROR(Entity);
    const TResult<FComponentPart> Part = GetPart(*Entity, Arguments);
    ENGINE_RETURN_IF_ERROR(Part);
    const FString& To = Arguments.GetArgument("to");
    if (To != "up" && To != "down")
    {
        return MakeError("--to must be up or down.");
    }
    if (Part->Behavior == nullptr)
    {
        return MakeError("Only behaviors run in an order.");
    }
    const int32 From = Entity->GetBehaviors().Find(Part->Behavior);
    const int32 Place = From + (To == "up" ? -1 : 1);
    if (Place < 0 || Place >= Entity->GetBehaviors().Num())
    {
        return MakeError("It is already {}.", To == "up" ? "first" : "last");
    }

    // An instance's file does not hold the order of the behaviors that its prefab gives it
    const BBehavior* const Neighbor = Entity->GetBehaviors()[Place];
    for (const FComponentPart& Swapped : Context.Types->GetParts(*Entity))
    {
        if ((Swapped.Behavior == Part->Behavior || Swapped.Behavior == Neighbor) && IsFromPrefab(*Entity, Swapped.Key))
        {
            return MakeError("{} comes from the prefab of '{}', whose behaviors run first and in its order: change the "
                             "order in the prefab, or unpack the instance first with prefab.unpack.",
                MComponentRegistry::GetDisplayName(Swapped), Entity->GetName());
        }
    }
    GetTransactions().Modify(*Entity);
    TArray<TUniquePtr<BBehavior>>& Behaviors = Entity->EditComponent<CBehaviorListComponent>().Behaviors;
    std::swap(Behaviors[From], Behaviors[Place]);
    return FinishValues(*Entity, FString::Format("{} of '{}' runs {} now.", MComponentRegistry::GetDisplayName(*Part),
        Entity->GetName(), To == "up" ? "earlier" : "later"));
}

void MWorldCommandRunner::RegisterValueCommands(MCommandRegistry& Commands, const TSharedPtr<MWorldCommandRunner>& Runner)
{
    const FAuthoringCommandContext& Context = Runner->Context;
    const FCommandInput Entity = LWorldCommandsLibrary::GetEntityInput();
    const FCommandInput Component = FCommandInput::MakeRequired("component", "text", "The component's name, such as Sprite");

    FCommandDesc Copy("component.copy", "Copy Component");
    Copy.Category = "Component";
    Copy.Description = "Puts the values of a component on the clipboard.";
    Copy.Inputs = {Entity, Component};
    Copy.Run = MCommandRegistry::Bind(Runner, &MWorldCommandRunner::CopyValues);
    Commands.Register(MoveTemp(Copy));

    FCommandDesc Paste("component.paste", "Paste Values");
    Paste.Category = "Component";
    Paste.Description = "Gives a component the values that Copy Component took from another of its kind.";
    Paste.Inputs = {Entity, Component};
    LAuthoringCommandsLibrary::RegisterEdit(Commands, MoveTemp(Paste), Context,
        MCommandRegistry::Bind(Runner, &MWorldCommandRunner::PasteValues));

    FCommandDesc Reset("component.reset", "Reset Component");
    Reset.Category = "Component";
    Reset.Description = "Sets every value of a component back to its default, or on an instance to its prefab's.";
    Reset.Inputs = {Entity, Component};
    LAuthoringCommandsLibrary::RegisterEdit(Commands, MoveTemp(Reset), Context,
        MCommandRegistry::Bind(Runner, &MWorldCommandRunner::ResetValues));

    FCommandDesc Move("component.move", "Change Behavior Order");
    Move.Category = "Component";
    Move.Description = "Runs it earlier or later than the others.";
    Move.Inputs = {Entity, Component, FCommandInput::MakeRequired("to", "up | down", "Up runs earlier")};
    LAuthoringCommandsLibrary::RegisterEdit(Commands, MoveTemp(Move), Context,
        MCommandRegistry::Bind(Runner, &MWorldCommandRunner::MoveBehavior));
}
