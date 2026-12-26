#include "Sandbox/Commands/Libraries/LSandboxCommandsLibrary.h"

#include "Authoring/Commands/Libraries/LWorldCommandsLibrary.h"
#include "Authoring/Transactions/Objects/MScopedTransaction.h"
#include "Authoring/Transactions/Objects/MTransactions.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "World/Objects/MWorld.h"
#include "World/Types/FEntity.h"

void LSandboxCommandsLibrary::Register(MCommandRegistry& Commands)
{
    FCommandDesc Describe("sandbox.describe", "Describe Entity");
    Describe.Category = "Sandbox";
    Describe.Description = "Says what an entity holds: its children, its behaviors and where it is.";
    Describe.Inputs.Add(FCommandInput::MakeRequired("entity", "entity", "The entity to describe"));
    Describe.Menus = {"Outliner.Context", "Viewport.Context"};
    Describe.bReadsOnly = true;
    Describe.Run = [&Commands](const FCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        MWorld& World = MTransactions::FromCommands(Commands).GetWorld();
        const TResult<FEntity> Found = LWorldCommandsLibrary::FindEntity(World, Arguments.GetArgument("entity"));
        ENGINE_RETURN_IF_ERROR(Found);
        const FEntity Entity = Found.GetValue();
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
    AssetId.Run = [](const FCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        return FCommandResult(FString::Format("Its id is {}.", Arguments.GetArgument("asset")));
    };
    Commands.Register(MoveTemp(AssetId));

    FCommandDesc Delay("sandbox.add-delay", "Add Delay");
    Delay.Category = "Sandbox";
    Delay.Description = "Puts a delay between two steps that run one after the other.";
    Delay.Inputs = {FCommandInput::MakeRequired("graph", "asset", "The flow"), FCommandInput::MakeRequired("link", "link id", "The link between the two steps"),
        FCommandInput::MakeRequired("from", "pin", "Where the link starts"), FCommandInput::MakeRequired("to", "pin", "Where it ends"),
        FCommandInput::MakeRequired("at", "vector2", "The place of the delay")};
    Delay.Menus = {"Graph.Flow.Link"};
    Delay.bUndoable = true;
    Delay.Run = [&Commands](const FCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        const FString& Graph = Arguments.GetArgument("graph");
        const FString& To = Arguments.GetArgument("to");
        if (!To.EndsWith(".Execute"))
        {
            return MakeError("A delay goes only between two steps that run.");
        }

        // One transaction, so one undo takes back the node and its links. The new link from the first step replaces the old one
        const FString Id = FString::Format("delay-{}", Arguments.GetArgument("link"));
        const MScopedTransaction Transaction(MTransactions::FromCommands(Commands), "Add Delay", EChangeSource::Editor);
        ENGINE_RETURN_IF_ERROR(Commands.Run("graph.add", FCommandArguments().SetArgument("graph", Graph).SetArgument("type", "FlowDelayStep")
            .SetArgument("id", Id).SetArgument("from", Arguments.GetArgument("from")).SetArgument("at", Arguments.GetArgument("at")), EChangeSource::Editor));
        ENGINE_RETURN_IF_ERROR(Commands.Run("graph.link", FCommandArguments().SetArgument("graph", Graph)
            .SetArgument("from", FString::Format("{}.Exit", Id)).SetArgument("to", To), EChangeSource::Editor));
        return FCommandResult("Added a delay.");
    };
    Commands.Register(MoveTemp(Delay));

    FCommandDesc Count("sandbox.count", "Count Entities");
    Count.Category = "Sandbox";
    Count.Description = "Counts the entities of the open scene.";
    Count.bReadsOnly = true;
    Count.Run = [&Commands](const FCommandArguments&) -> TResult<FCommandResult>
    {
        const int32 Entities = MTransactions::FromCommands(Commands).GetWorld().GetEntityCount();
        return FCommandResult(FString::Format("The scene holds {}.", FString::FormatCount(Entities, "entity", "entities")));
    };
    Commands.Register(MoveTemp(Count));
}
