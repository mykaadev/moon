#include "Commands/FSandboxCommands.h"

#include "Commands/Library/FWorldCommands.h"
#include "Commands/MCommandArguments.h"
#include "Commands/MCommands.h"
#include "Transactions/MTransactions.h"
#include "World/MEntity.h"
#include "World/MWorld.h"

void FSandboxCommands::Register(MCommands& Commands)
{
    MCommands* const Registry = &Commands;
    Commands.Register({
        .Id = "sandbox.describe",
        .Title = "Describe Entity",
        .Category = "Sandbox",
        .Description = "Says what an entity holds: its children, its behaviors and where it is.",
        .Inputs = {{.Name = "entity", .Type = "entity", .bRequired = true, .Description = "The entity to describe"}},
        .Run = [Registry](const MCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        const TResult<MEntity> Found = FWorldCommands::GetOptionalEntity(MTransactions::FromCommands(*Registry).GetWorld(), Arguments, "entity");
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
            .Entity = Entity.GetNumber(),
        };
    },
        .Menus = {"Outliner.Context", "Viewport.Context"},
    });
    Commands.Register({
        .Id = "sandbox.count",
        .Title = "Count Entities",
        .Category = "Sandbox",
        .Description = "Counts the entities of the open scene.",
        .Run = [Registry](const MCommandArguments&) -> TResult<FCommandResult>
    {
        const int32 Entities = MTransactions::FromCommands(*Registry).GetWorld().GetEntityCount();
        return FCommandResult{.Message = FString::Format("The scene holds {}.", FString::FormatCount(Entities, "entity", "entities"))};
    },
    });
}
