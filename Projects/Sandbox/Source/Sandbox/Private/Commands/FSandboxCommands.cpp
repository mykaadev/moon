#include "Commands/FSandboxCommands.h"

#include "Commands/Library/FWorldCommands.h"
#include "Commands/MCommandArguments.h"
#include "Commands/MCommands.h"
#include "Transactions/MTransactions.h"
#include "World/MEntity.h"
#include "World/MWorld.h"

void FSandboxCommands::Register(MCommands& Commands)
{
    FCommandDesc Describe("sandbox.describe", "Describe Entity");
    Describe.Category = "Sandbox";
    Describe.Description = "Says what an entity holds: its children, its behaviors and where it is.";
    Describe.Inputs.Add(FCommandInput::MakeRequired("entity", "entity", "The entity to describe"));
    Describe.Menus = {"Outliner.Context", "Viewport.Context"};
    Describe.bReadsOnly = true;
    Describe.Run = [&Commands](const MCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        MWorld& World = MTransactions::FromCommands(Commands).GetWorld();
        const TResult<MEntity> Found = FWorldCommands::FindEntity(World, Arguments.GetArgument("entity"));
        ENGINE_RETURN_IF_ERROR(Found);
        const MEntity Entity = Found.GetValue();
        const FString Children = FString::FormatCount(Entity.GetChildren().Num(), "child", "children");
        const FString Behaviors = FString::FormatCount(Entity.GetBehaviors().Num(), "behavior", "behaviors");
        const FVector Location = Entity.ComputeWorldTransform().Location;
        const FString Message = FString::Format("{}: {}, {}, at [{:.0f}, {:.0f}, {:.0f}]", Entity.GetName(), Children, Behaviors,
            Location.X, Location.Y, Location.Z);
        return FCommandResult(Message, Entity.GetNumber());
    };
    Commands.Register(MoveTemp(Describe));

    FCommandDesc AssetId("sandbox.asset-id", "Show Asset Id");
    AssetId.Category = "Sandbox";
    AssetId.Description = "Says the id of the asset that a menu was opened on, to use it in code.";
    AssetId.Inputs.Add(FCommandInput::MakeRequired("asset", "id", "The id that the menu gives"));
    AssetId.Menus = {"ContentBrowser.Context", "Graph.Node"};
    AssetId.bReadsOnly = true;
    AssetId.Run = [](const MCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        return FCommandResult(FString::Format("Its id is {}.", Arguments.GetArgument("asset")));
    };
    Commands.Register(MoveTemp(AssetId));

    FCommandDesc Count("sandbox.count", "Count Entities");
    Count.Category = "Sandbox";
    Count.Description = "Counts the entities of the open scene.";
    Count.bReadsOnly = true;
    Count.Run = [&Commands](const MCommandArguments&) -> TResult<FCommandResult>
    {
        const int32 Entities = MTransactions::FromCommands(Commands).GetWorld().GetEntityCount();
        return FCommandResult(FString::Format("The scene holds {}.", FString::FormatCount(Entities, "entity", "entities")));
    };
    Commands.Register(MoveTemp(Count));
}
