#include "Commands/FSandboxCommands.h"

#include "Commands/Library/FWorldCommands.h"
#include "Commands/MCommandArguments.h"
#include "Commands/MCommands.h"
#include "World/MEntity.h"
#include "World/MWorld.h"

void FSandboxCommands::Register(MCommands& Commands)
{
    MCommands* const Registry = &Commands;
    const auto RunDescribe = [Registry](const MCommandArguments& Arguments)
    {
        return Describe(*Registry, Arguments);
    };
    const auto RunCount = [Registry](const MCommandArguments&)
    {
        return Count(*Registry);
    };
    Commands.Register({
        .Id = "sandbox.describe",
        .Title = "Describe Entity",
        .Category = "Sandbox",
        .Description = "Says what an entity holds: its children, its behaviors and where it is.",
        .Inputs = {{.Name = "entity", .Type = "entity", .bRequired = true, .Description = "The entity to describe"}},
        .Run = RunDescribe,
        .Menus = {"Outliner.Context", "Viewport.Context"},
    });
    Commands.Register({
        .Id = "sandbox.count",
        .Title = "Count Entities",
        .Category = "Sandbox",
        .Description = "Counts the entities of the open scene.",
        .Run = RunCount,
        .Menus = {"MainMenu.Tools"},
    });
}

TResult<FCommandResult> FSandboxCommands::Describe(MCommands& Commands, const MCommandArguments& Arguments)
{
    const TResult<MEntity> Found = FWorldCommands::GetOptionalEntity(Commands.GetTransactions().GetWorld(), Arguments, "entity");
    ENGINE_RETURN_IF_ERROR(Found);
    const MEntity Entity = Found.GetValue();
    if (!Entity.IsValid())
    {
        return MakeError("Name the entity to describe with --entity.");
    }
    const FVector Location = Entity.ComputeWorldTransform().Location;
    return FCommandResult{
        .Message = FString::Format("{}: {}, {}, at [{:.0f}, {:.0f}, {:.0f}]", Entity.GetName(),
            FString::FormatCount(Entity.GetChildren().Num(), "child", "children"),
            FString::FormatCount(Entity.GetBehaviors().Num(), "behavior", "behaviors"), Location.X, Location.Y, Location.Z),
        .Entity = Entity,
    };
}

TResult<FCommandResult> FSandboxCommands::Count(MCommands& Commands)
{
    const int32 Entities = Commands.GetTransactions().GetWorld().GetEntityCount();
    return FCommandResult{.Message = FString::Format("The scene holds {}.", FString::FormatCount(Entities, "entity", "entities"))};
}
