#include "Assets/MAssetKinds.h"
#include "Assets/MAssetLoader.h"
#include "Assets/MAssetRegistry.h"
#include "Commands/Library/FWorldCommands.h"
#include "Commands/MCommands.h"
#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Logging/Library/FLog.h"
#include "Modules/FTestRegistries.h"
#include "Modules/MRegistries.h"
#include "Scenes/Library/FScene.h"
#include "Transactions/MScopedTransaction.h"
#include "Transactions/MTransactions.h"

#include <doctest/doctest.h>

// A world with the world's commands, as an editor has
class FCommandTestWorld final
{
public: // Functions
    FCommandTestWorld()
    {
        FWorldCommands::Register(Commands,
            {
                .Types = &Types,
                .CanEdit = [this]()
        {
            return bCanEdit;
        },
                .GetSelection = [this]()
        {
            return Selection;
        },
                .GetSelectedEntities = [this]()
        {
            return SelectedEntities;
        },
                .Select = [this](MEntity Entity)
        {
            Selection = Entity;
        },
            });
    }

    /** Runs Line from the console and checks that it worked */
    FCommandResult Run(FStringView Line)
    {
        TResult<FCommandResult> Result = Commands.RunLine(Line, EChangeSource::Console);
        INFO(Line);
        REQUIRE(Result.IsOk());
        return *Result;
    }

    /** Runs Line, which must work, and gives the entity it is about */
    MEntity RunEntity(FStringView Line)
    {
        return FWorldCommands::GetResultEntity(MTransactions::FromCommands(Commands).GetWorld(), Run(Line));
    }

    /** The message of the error that Line gives */
    FString Fail(FStringView Line)
    {
        const TResult<FCommandResult> Result = Commands.RunLine(Line, EChangeSource::Console);
        INFO(Line);
        REQUIRE(Result.IsError());
        return Result.GetError().Message;
    }

public: // Variables
    TUniquePtr<MWorld> World = MWorld::Create();
    MComponentRegistry Types;
    MTransactions Transactions{*World, Types};
    MCommands Commands{Transactions};
    MEntity Selection;

    /** Every selected entity, for commands that take --entities */
    TArray<MEntity> SelectedEntities;
    bool bCanEdit = true;
};

TEST_CASE("Arguments read --name=value words, and words without dashes continue a value")
{
    const FCommandDesc Create{.Id = "entity.create",
        .Title = "Create Entity",
        .Category = "Entity",
        .Description = "",
        .Inputs = {{.Name = "name", .Type = "text", .bRequired = true}, {.Name = "location", .Type = "vector"}}};
    const TArray<FString> Words = FString("--name=Big Rock --location=[1, 2, 3] --quiet").Split(" ", true);
    const TResult<MCommandArguments> Arguments = MCommandArguments::Parse(Words, Create);
    REQUIRE(Arguments.IsOk());
    CHECK(*Arguments->Find("name") == "Big Rock");
    CHECK(*Arguments->Find("location") == "[1, 2, 3]");
    CHECK(*Arguments->Find("quiet") == "true");
    CHECK(Arguments->Find("parent") == nullptr);
    CHECK(Arguments->IsOn("quiet"));
    CHECK_FALSE(Arguments->IsOn("parent"));
    MCommandArguments Off;
    CHECK_FALSE(Off.Set("quiet", "false").IsOn("quiet"));
    CHECK(Arguments->ToString() == "--name=Big Rock --location=[1, 2, 3] --quiet=true");
}

TEST_CASE("The first words give a command's first required input, and usage shows it first")
{
    const FCommandDesc Open{.Id = "scene.open",
        .Title = "Open Scene",
        .Category = "Scene",
        .Description = "",
        .Inputs = {{.Name = "discard", .Type = "bool"}, {.Name = "scene", .Type = "asset", .bRequired = true}}};
    const TArray<FString> Words = FString("Big Arena --discard").Split(" ", true);
    const TResult<MCommandArguments> Arguments = MCommandArguments::Parse(Words, Open);
    REQUIRE(Arguments.IsOk());
    CHECK(*Arguments->Find("scene") == "Big Arena");
    CHECK(Arguments->IsOn("discard"));
    CHECK(MCommands::GetUsage(Open) == "scene.open <scene> [--discard=<bool>]");

    // An input given twice, by position and by name, is refused
    const TArray<FString> Twice = FString("Arena --scene=Harbor").Split(" ", true);
    const TResult<MCommandArguments> Doubled = MCommandArguments::Parse(Twice, Open);
    REQUIRE(Doubled.IsError());
    CHECK(Doubled.GetError().Message.Contains("scene is given twice"));

    // Words after a named input continue its value, so the input without a name must come first
    const TArray<FString> Late = FString("--discard Arena").Split(" ", true);
    const TResult<MCommandArguments> Continued = MCommandArguments::Parse(Late, Open);
    REQUIRE(Continued.IsOk());
    CHECK(Continued->Find("scene") == nullptr);

    // Without a required input, the first input that is not a switch takes the first words
    const FCommandDesc Create{.Id = "entity.create",
        .Title = "Create Entity",
        .Category = "Entity",
        .Description = "",
        .Inputs = {{.Name = "name", .Type = "text"}, {.Name = "location", .Type = "vector"}}};
    const TArray<FString> Rock = FString("Big Rock --location=[0, 120, 0]").Split(" ", true);
    const TResult<MCommandArguments> Created = MCommandArguments::Parse(Rock, Create);
    REQUIRE(Created.IsOk());
    CHECK(*Created->Find("name") == "Big Rock");
    CHECK(MCommands::GetUsage(Create) == "entity.create [<name>] [--location=<vector>]");

    // A command whose only input is a switch takes nothing by position, and says how it is used
    const FCommandDesc Save{.Id = "file.saveAll",
        .Title = "Save All",
        .Category = "File",
        .Description = "",
        .Inputs = {{.Name = "discard", .Type = "bool"}}};
    const TArray<FString> Loose = FString("Rock").Split(" ");
    const TResult<MCommandArguments> Parsed = MCommandArguments::Parse(Loose, Save);
    REQUIRE(Parsed.IsError());
    CHECK(Parsed.GetError().Message.Contains("Use: file.saveAll [--discard=<bool>]"));
}

TEST_CASE("Commands check their inputs and whether they can run")
{
    FCommandTestWorld Test;
    CHECK(Test.Fail("entity.fly").Contains("no command"));
    CHECK(Test.Fail("entity.rename --name=Hero").Contains("Nothing is selected"));
    CHECK(Test.Fail("entity.rename --entity=Ship").Contains("needs <name>"));
    CHECK(Test.Fail("entity.rename --entity=Ship").Contains("Use: entity.rename"));
    CHECK(Test.Fail("entity.create --color=red").Contains("no input --color"));
    Test.bCanEdit = false;
    CHECK_FALSE(Test.Commands.CanRun("entity.create"));
    CHECK(Test.Fail("entity.create").Contains("cannot run now"));
    CHECK(Test.Transactions.Num() == 0);
}

// Keeps the warnings written while it listens
class FWarningListener final : public ILogListener
{
public: // Functions
    //~ Begin ILogListener
    void OnLogLine(const FLogLine& Line) override
    {
        if (Line.Level == ELogLevel::Warning)
        {
            Warnings.Add(Line.Message);
        }
    }
    //~ End ILogListener

public: // Variables
    /** The warnings, oldest first */
    TArray<FString> Warnings;
};

TEST_CASE("A command that fails from the editor warns once in the log; the console and tools print their own errors")
{
    FCommandTestWorld Test;
    FWarningListener Listener;
    FLog::AddListener(Listener);
    (void)Test.Commands.RunLine("entity.rename --entity=Nope --name=Hero", EChangeSource::Editor);
    (void)Test.Commands.RunLine("entity.create --=Rock", EChangeSource::Editor);
    (void)Test.Commands.RunLine("entity.fly", EChangeSource::Console);
    (void)Test.Commands.RunLine("entity.fly", EChangeSource::Tool);
    (void)Test.Commands.RunLine("entity.create --name=Rock", EChangeSource::Editor);
    FLog::RemoveListener(Listener);

    REQUIRE(Listener.Warnings.Num() == 2);
    CHECK(Listener.Warnings[0].StartsWith("entity.rename"));
    CHECK(Listener.Warnings[1].StartsWith("entity.create --=Rock"));
    CHECK(Test.Commands.GetRunCount() == 5);
}

TEST_CASE("A history closed with a transaction still open drops it from history with one warning, the change left in the world")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const MComponentRegistry Types;
    FWarningListener Listener;
    FLog::AddListener(Listener);
    {
        MTransactions Transactions{*World, Types};
        Transactions.Begin("Move Rock", EChangeSource::Editor);
        Transactions.Modify(World->CreateEntity("Rock"));
    }
    FLog::RemoveListener(Listener);

    REQUIRE(Listener.Warnings.Num() == 1);
    CHECK(Listener.Warnings[0].Contains("Move Rock"));
    CHECK(World->Find("Rock").IsValid());
}

TEST_CASE("A command with menus shows in each menu it names, in the order commands were registered")
{
    FCommandTestWorld Test;
    const auto Answer = [](const MCommandArguments&)
    {
        return TResult<FCommandResult>(FCommandResult{});
    };
    Test.Commands.Register({.Id = "game.inspect",
        .Title = "Inspect",
        .Category = "Game",
        .Description = "Inspects an entity",
        .Run = Answer,
        .Menus = {"Outliner.Context", "MainMenu.Entity"}});
    Test.Commands.Register({.Id = "game.report",
        .Title = "Report",
        .Category = "Game",
        .Description = "Reports on the scene",
        .Run = Answer,
        .Menus = {"MainMenu.Entity"}});

    const TArray<const FCommandDesc*> Entity = Test.Commands.GetMenuCommands("MainMenu.Entity");
    REQUIRE(Entity.Num() == 2);
    CHECK(Entity[0]->Id == "game.inspect");
    CHECK(Entity[1]->Id == "game.report");
    REQUIRE(Test.Commands.GetMenuCommands("Outliner.Context").Num() == 1);
    CHECK(Test.Commands.GetMenuCommands("Details.Property").IsEmpty());

    Test.Commands.Unregister("game.inspect");
    CHECK(Test.Commands.GetMenuCommands("Outliner.Context").IsEmpty());
}

TEST_CASE("Entity commands make, rename, duplicate and delete entities, and each one undoes")
{
    FCommandTestWorld Test;
    const MEntity Rock = Test.RunEntity("entity.create --name=Rock --location=[0, 120, 0]");
    CHECK(Test.Selection == Rock);
    CHECK(Rock.Get<FTransformComponent>().Local.Location == FVector{0.0f, 120.0f, 0.0f});
    const MEntity Copy = Test.RunEntity("entity.duplicate");
    REQUIRE(Copy.GetName() == "Rock 2");
    const FEntityId CopyId = Copy.GetId();
    CHECK(Copy.Get<FTransformComponent>().Local.Location == FVector{0.0f, 120.0f, 0.0f});
    CHECK(Test.RunEntity("entity.create --name=Rock 2").GetName() == "Rock 3");
    Test.Run("entity.rename --entity=Rock 3 --name=Pebble");
    CHECK(Test.World->Find("Pebble").IsValid());

    // History lists each command, the newest last
    REQUIRE(Test.Transactions.Num() == 4);
    CHECK(Test.Transactions.GetInfo(3).Title == "Rename Entity");
    CHECK(Test.Transactions.GetInfo(3).Source == EChangeSource::Console);
    REQUIRE(Test.Transactions.GetInfo(3).Commands.Num() == 1);
    CHECK(Test.Transactions.GetInfo(3).Commands[0] == "entity.rename --entity=Rock 3 --name=Pebble");

    CHECK(Test.Transactions.Undo());
    CHECK(Test.World->Find("Rock 3").IsValid());
    CHECK(Test.Transactions.Undo());
    CHECK(Test.World->GetEntityCount() == 2);
    CHECK(Test.Transactions.Undo());
    CHECK(Test.World->GetEntityCount() == 1);
    // The copy comes back as a new entity with its old id; the old handle stays gone
    CHECK(Test.Transactions.Redo());
    CHECK(Test.World->GetEntityCount() == 2);
    CHECK_FALSE(Copy.IsValid());
    CHECK(Test.World->FindById(CopyId).GetName() == "Rock 2");

    // A new change forgets what was undone
    CHECK(Test.Transactions.CanRedo());
    Test.Run("entity.rename --entity=Rock --name=Boulder");
    CHECK_FALSE(Test.Transactions.CanRedo());
    CHECK(Test.Transactions.Num() == 3);
}

TEST_CASE("Undoing a deletion brings back the entities, their ids, components and parents")
{
    FCommandTestWorld Test;
    const MEntity Ship = Test.RunEntity("entity.create --name=Ship");
    const MEntity Flame = Test.RunEntity("entity.create --name=Flame --parent=Ship --location=[-40, 0, 0]");
    const FEntityId ShipId = Ship.GetId();
    const FEntityId FlameId = Flame.GetId();
    Test.Run("component.add --entity=Flame --component=Sprite");
    Test.Run("property.set --entity=Flame --path=Sprite.Tint --value=\"#FF8000FF\"");
    Test.Run("entity.delete --entities=Ship");
    CHECK_FALSE(Ship.IsValid());
    CHECK_FALSE(Flame.IsValid());
    CHECK(Test.World->GetEntityCount() == 0);
    CHECK_FALSE(Test.Selection.IsValid());

    // They come back as new entities with their old ids; the old handles stay gone
    REQUIRE(Test.Transactions.Undo());
    CHECK_FALSE(Ship.IsValid());
    const MEntity NewShip = Test.World->FindById(ShipId);
    const MEntity NewFlame = Test.World->FindById(FlameId);
    REQUIRE(NewShip.IsValid());
    REQUIRE(NewFlame.IsValid());
    CHECK(NewFlame.GetParent() == NewShip);
    CHECK(NewFlame.Get<FTransformComponent>().Local.Location == FVector{-40.0f, 0.0f, 0.0f});
    CHECK(NewFlame.Get<FSpriteComponent>().Tint == FColor{255, 128, 0, 255});
    CHECK_FALSE(NewShip.Has<FSpriteComponent>());

    // Further back: the tint, then the sprite, then the flame
    REQUIRE(Test.Transactions.Undo());
    CHECK(NewFlame.Get<FSpriteComponent>().Tint == FColor::White());
    REQUIRE(Test.Transactions.Undo());
    CHECK_FALSE(NewFlame.Has<FSpriteComponent>());
    REQUIRE(Test.Transactions.Undo());
    CHECK_FALSE(NewFlame.IsValid());
    CHECK(NewShip.IsValid());

    // And forward again, to the deletion
    while (Test.Transactions.Redo())
    {
    }
    CHECK(Test.World->GetEntityCount() == 0);
    REQUIRE(Test.Transactions.Undo());
    CHECK(Test.World->FindById(FlameId).GetParent() == Test.World->FindById(ShipId));
}

TEST_CASE("Undo finds an entity by its id even when another entity took its old storage slot")
{
    FCommandTestWorld Test;
    const MEntity Rock = Test.RunEntity("entity.create --name=Rock");
    const FEntityId RockId = Rock.GetId();
    Test.Run("entity.delete --entities=Rock");

    // Made outside the history, so it may take the rock's slot
    const MEntity Other = Test.World->CreateEntity("Other");
    REQUIRE(Test.Transactions.Undo());
    CHECK(Other.IsValid());
    CHECK(Other.GetName() == "Other");
    CHECK(Test.World->FindById(RockId).GetName() == "Rock");
    REQUIRE(Test.Transactions.Redo());
    CHECK_FALSE(Test.World->FindById(RockId).IsValid());
    CHECK(Other.IsValid());
}

TEST_CASE("Property commands check the value and its limits, and leave it alone when it is wrong")
{
    FCommandTestWorld Test;
    const MEntity Ship = Test.RunEntity("entity.create --name=Ship");
    Test.Run("component.add --component=FSpriteComponent");
    FSpriteComponent& Sprite = Ship.Edit<FSpriteComponent>();

    CHECK(Test.Run("property.set --path=Sprite.Size --value=[64, 32]")
            .Message.Contains("[100.0, 100.0] \xE2\x86\x92 [64.0, 32.0]"));
    CHECK(Sprite.Size == FVector2{64.0f, 32.0f});
    CHECK(Test.Fail("property.set --path=Sprite.Size --value=[-1, 32]").Contains("must be at least 0"));
    CHECK(Test.Fail("property.set --path=Sprite.Size --value=\"big\"").Contains("Size"));
    CHECK(Sprite.Size == FVector2{64.0f, 32.0f});
    CHECK(Test.Fail("property.set --path=Sprite.Shine --value=1").Contains("no property named 'Shine'"));
    CHECK(Test.Fail("property.set --path=Camera.ViewSize --value=1").Contains("no Camera component"));
    CHECK(Test.Fail("property.set --path=Sprite --value=1").Contains("component and a property"));

    Test.Run("property.set --path=Transform.Local.Location --value=[5, 6, 7]");
    CHECK(Ship.Get<FTransformComponent>().Local.Location == FVector{5.0f, 6.0f, 7.0f});
    CHECK(Ship.Get<FTransformComponent>().World.Location == FVector{5.0f, 6.0f, 7.0f});
    Test.Run("property.reset --path=Sprite.Size");
    CHECK(Sprite.Size == FVector2{100.0f, 100.0f});

    CHECK(Test.Fail("component.remove --component=Name").Contains("keeps its name"));
    CHECK(Test.Fail("component.add --component=Sprite").Contains("already"));
    Test.Run("component.remove --component=Sprite");
    CHECK_FALSE(Ship.Has<FSpriteComponent>());
    REQUIRE(Test.Transactions.Undo());
    REQUIRE(Ship.Has<FSpriteComponent>());
    CHECK(Ship.Get<FSpriteComponent>().Size == FVector2{100.0f, 100.0f});
}

// A behavior with a variable, as a game's script has
class MCommandTestSpinner final : public MBehavior
{
public: // Variables
    /** Degrees per second */
    MPROPERTY(EditAnywhere)
    float Speed = 90.0f;
};

TEST_CASE("Behaviors are added, changed, switched off and removed as components are, and each change undoes")
{
    FCommandTestWorld Test;
    Test.Types.Register<MCommandTestSpinner>();
    const MEntity Rock = Test.RunEntity("entity.create --name=Rock");
    Test.Run("component.add --component=CommandTestSpinner");
    REQUIRE(Rock.FindBehavior<MCommandTestSpinner>() != nullptr);

    Test.Run("property.set --path=CommandTestSpinner.Speed --value=45");
    CHECK(Rock.FindBehavior<MCommandTestSpinner>()->Speed == 45.0f);
    Test.Run("property.set --path=CommandTestSpinner.bEnabled --value=false");
    CHECK_FALSE(Rock.FindBehavior<MCommandTestSpinner>()->IsEnabled());
    REQUIRE(Test.Transactions.Undo());
    CHECK(Rock.FindBehavior<MCommandTestSpinner>()->IsEnabled());

    // Removed, then brought back by undo with its speed
    Test.Run("component.remove --component=CommandTestSpinner");
    CHECK(Rock.GetBehaviors().IsEmpty());
    REQUIRE(Test.Transactions.Undo());
    REQUIRE(Rock.FindBehavior<MCommandTestSpinner>() != nullptr);
    CHECK(Rock.FindBehavior<MCommandTestSpinner>()->Speed == 45.0f);

    // Undoing the add takes it off
    REQUIRE(Test.Transactions.Undo());
    REQUIRE(Test.Transactions.Undo());
    CHECK(Rock.GetBehaviors().IsEmpty());
}

// A behavior that works out a value of its own from the one people set
class MCommandTestOrbit final : public MBehavior
{
public: // Functions
    void OnValidate() override
    {
        Diameter = Radius * 2.0f;
        ++Validations;
    }

public: // Variables
    /** Centimeters from the center */
    MPROPERTY(EditAnywhere)
    float Radius = 10.0f;

    /** Twice the radius, worked out when it changes */
    MPROPERTY(VisibleAnywhere, Transient)
    float Diameter = 20.0f;

    /** How many times its values were checked */
    int32 Validations = 0;
};

TEST_CASE("A behavior checks its values after a command, a reset and an undo set them")
{
    FCommandTestWorld Test;
    Test.Types.Register<MCommandTestOrbit>();
    const MEntity Moon = Test.RunEntity("entity.create --name=Moon");
    Test.Run("component.add --component=CommandTestOrbit");
    MCommandTestOrbit* Orbit = Moon.FindBehavior<MCommandTestOrbit>();
    REQUIRE(Orbit != nullptr);

    Test.Run("property.set --path=CommandTestOrbit.Radius --value=30");
    CHECK(Orbit->Diameter == 60.0f);
    Test.Run("property.reset --path=CommandTestOrbit.Radius");
    CHECK(Orbit->Diameter == 20.0f);

    // Undo reads the values back as text, so the behavior checks them again
    REQUIRE(Test.Transactions.Undo());
    Orbit = Moon.FindBehavior<MCommandTestOrbit>();
    REQUIRE(Orbit != nullptr);
    CHECK(Orbit->Radius == 30.0f);
    CHECK(Orbit->Diameter == 60.0f);
    CHECK(Orbit->Validations > 0);

    // A wrong value is refused and leaves nothing to check
    const int32 Before = Orbit->Validations;
    (void)Test.Fail("property.set --path=CommandTestOrbit.Radius --value=wide");
    CHECK(Orbit->Validations == Before);
}

TEST_CASE("An entity can have two behaviors of one type, each with its own key, saved, edited and undone apart")
{
    FCommandTestWorld Test;
    Test.Types.Register<MCommandTestSpinner>();
    const MEntity Rock = Test.RunEntity("entity.create --name=Rock");
    Test.Run("component.add --component=CommandTestSpinner");
    Test.Run("component.add --component=CommandTestSpinner");
    REQUIRE(Rock.GetBehaviors().Num() == 2);
    MCommandTestSpinner* const First = dynamic_cast<MCommandTestSpinner*>(Rock.GetBehaviors()[0]);
    MCommandTestSpinner* const Second = dynamic_cast<MCommandTestSpinner*>(Rock.GetBehaviors()[1]);

    // The second is CommandTestSpinner-2
    Test.Run("property.set --path=CommandTestSpinner-2.Speed --value=30");
    CHECK(First->Speed == 90.0f);
    CHECK(Second->Speed == 30.0f);
    const TArray<FComponentPart> Parts = Test.Types.GetParts(Rock);
    REQUIRE(!Parts.IsEmpty());
    CHECK(Parts.Last().Key == "CommandTestSpinner-2");
    CHECK(MComponentRegistry::GetDisplayName(Parts.Last()) == "Command Test Spinner (2)");
    CHECK(Test.Fail("property.set --path=CommandTestSpinner-3.Speed --value=1").Contains("has no"));

    // Removing the first makes the second the only one; undo brings both back, in their order
    Test.Run("component.remove --component=CommandTestSpinner");
    REQUIRE(Rock.GetBehaviors().Num() == 1);
    CHECK(Rock.FindBehavior<MCommandTestSpinner>()->Speed == 30.0f);
    REQUIRE(Test.Transactions.Undo());
    REQUIRE(Rock.GetBehaviors().Num() == 2);
    CHECK(dynamic_cast<MCommandTestSpinner*>(Rock.GetBehaviors()[0])->Speed == 90.0f);
    CHECK(dynamic_cast<MCommandTestSpinner*>(Rock.GetBehaviors()[1])->Speed == 30.0f);

    // A duplicate has both
    const MEntity Copy = Test.RunEntity("entity.duplicate --entity=Rock");
    REQUIRE(Copy.GetBehaviors().Num() == 2);
    CHECK(dynamic_cast<MCommandTestSpinner*>(Copy.GetBehaviors()[1])->Speed == 30.0f);
}

TEST_CASE("Changes inside one transaction undo together, and a transaction that changed nothing is not kept")
{
    FCommandTestWorld Test;
    const MEntity Ship = Test.RunEntity("entity.create --name=Ship");
    {
        const MScopedTransaction Transaction(Test.Transactions, "Place Ship", EChangeSource::Editor);
        Test.Run("component.add --component=Sprite");
        Test.Run("property.set --path=Sprite.DrawOrder --value=30");
    }
    REQUIRE(Test.Transactions.Num() == 2);
    const FTransactionInfo& Place = Test.Transactions.GetInfo(1);
    CHECK(Place.Title == "Place Ship");
    CHECK(Place.Source == EChangeSource::Editor);
    CHECK(Place.Commands.Num() == 2);

    {
        const MScopedTransaction Nothing(Test.Transactions, "Look", EChangeSource::Editor);
        Test.Transactions.Modify(Ship);
    }
    CHECK(Test.Transactions.Num() == 2);
    Test.Transactions.Modify(Ship);
    CHECK(Test.Transactions.Num() == 2);

    REQUIRE(Test.Transactions.Undo());
    CHECK_FALSE(Ship.Has<FSpriteComponent>());
    CHECK(Test.Transactions.GetDoneCount() == 1);
    CHECK(FWorldCommands::GetReference(Ship) == "Ship");

    // With two entities named alike, one of them goes by its number; each reference finds its own entity
    const MEntity Twin = Test.World->CreateEntity("Ship");
    const FString ShipReference = FWorldCommands::GetReference(Ship);
    const FString TwinReference = FWorldCommands::GetReference(Twin);
    CHECK(ShipReference != TwinReference);
    CHECK((ShipReference.StartsWith("#") || TwinReference.StartsWith("#")));
    CHECK(FWorldCommands::FindEntity(*Test.World, ShipReference).GetValue() == Ship);
    CHECK(FWorldCommands::FindEntity(*Test.World, TwinReference).GetValue() == Twin);
}

TEST_CASE("Folders group entities in the Outliner; moving and renaming them undoes")
{
    FCommandTestWorld Test;
    const MEntity Slime = Test.RunEntity("entity.create --name=Slime");
    const MEntity Bat = Test.RunEntity("entity.create --name=Bat");
    Test.Run("entity.move --entities=Slime,Bat --folder=Enemies");
    CHECK(Slime.GetFolder() == "Enemies");
    CHECK(Bat.GetFolder() == "Enemies");
    Test.Run("folder.rename --folder=Enemies --name=Foes");
    CHECK(Slime.GetFolder() == "Foes");
    CHECK(Test.RunEntity("entity.duplicate --entity=Bat").GetFolder() == "Foes");
    CHECK(Test.Fail("folder.rename --folder=Nobody --name=X").Contains("No entity"));
    REQUIRE(Test.Transactions.Undo());
    REQUIRE(Test.Transactions.Undo());
    CHECK(Slime.GetFolder() == "Enemies");
    REQUIRE(Test.Transactions.Undo());
    CHECK(Slime.GetFolder().IsEmpty());
}

TEST_CASE("An entity switched off stays in the world, and switching undoes")
{
    FCommandTestWorld Test;
    const MEntity Ship = Test.RunEntity("entity.create --name=Ship");
    const MEntity Flame = Test.RunEntity("entity.create --name=Flame --parent=Ship");
    Test.Run("entity.setActive --entity=Ship --active=false");
    CHECK_FALSE(Ship.IsActive());
    CHECK_FALSE(Flame.IsActive());
    CHECK(Flame.IsActiveSelf());
    CHECK(Test.Fail("entity.setActive --active=maybe").Contains("true or false"));
    REQUIRE(Test.Transactions.Undo());
    CHECK(Ship.IsActive());
    CHECK(Flame.IsActive());
}

TEST_CASE("Copied entities paste with new ids and their children, and the paste undoes")
{
    FCommandTestWorld Test;
    Test.Run("entity.create --name=Ship");
    Test.Run("entity.create --name=Flame --parent=Ship");
    Test.Run("entity.create --name=Base");
    CHECK(Test.Run("edit.copy --entities=Ship").Message == "Copied 2 entities.");
    const FCommandResult Pasted = Test.Run("edit.paste --parent=Base");
    const MEntity PastedEntity = FWorldCommands::GetResultEntity(*Test.World, Pasted);
    CHECK(Pasted.Message == "Pasted 2 entities.");
    CHECK(PastedEntity.GetName() == "Ship 2");
    CHECK(PastedEntity.GetParent().GetName() == "Base");
    CHECK(PastedEntity.GetId() != FWorldCommands::FindEntity(*Test.World, "Ship")->GetId());
    CHECK(Test.World->GetEntityCount() == 5);
    REQUIRE(Test.Transactions.Undo());
    CHECK(Test.World->GetEntityCount() == 3);
    CHECK(Test.Run("entity.references --entity=Ship").Message.Contains("Nothing points at"));
}

TEST_CASE("A command's keys can change")
{
    FCommandTestWorld Test;
    CHECK(Test.Commands.SetShortcut("entity.duplicate", "Ctrl Shift D"));
    CHECK(Test.Commands.Find("entity.duplicate")->Shortcut == "Ctrl Shift D");
    CHECK_FALSE(Test.Commands.SetShortcut("no.such.command", "X"));
}

TEST_CASE("Without --entities, commands act on every selected entity, and each undoes as one step")
{
    FCommandTestWorld Test;
    const MEntity Rock = Test.RunEntity("entity.create --name=Rock");
    const MEntity Ship = Test.RunEntity("entity.create --name=Ship");
    (void)Test.Run("entity.create --name=Base");
    Test.SelectedEntities = {Rock, Ship};

    Test.Run("entity.move --folder=Field");
    CHECK(Rock.GetFolder() == "Field");
    CHECK(Ship.GetFolder() == "Field");
    CHECK(FWorldCommands::FindEntity(*Test.World, "Base")->GetFolder().IsEmpty());

    const FCommandResult Duplicated = Test.Run("entity.duplicate");
    CHECK(Duplicated.Message == "Duplicated 2 entities.");
    CHECK(FWorldCommands::FindEntity(*Test.World, "Rock 2").IsOk());
    CHECK(FWorldCommands::FindEntity(*Test.World, "Ship 2")->GetFolder() == "Field");
    REQUIRE(Test.Transactions.Undo());
    CHECK(FWorldCommands::FindEntity(*Test.World, "Rock 2").IsError());
    CHECK(FWorldCommands::FindEntity(*Test.World, "Ship 2").IsError());

    Test.Run("entity.delete");
    CHECK_FALSE(Rock.IsValid());
    CHECK_FALSE(Ship.IsValid());
    REQUIRE(Test.Transactions.Undo());
    CHECK(FWorldCommands::FindEntity(*Test.World, "Rock").IsOk());
    CHECK(FWorldCommands::FindEntity(*Test.World, "Ship").IsOk());
}

// One kind of mesh of FCommandTestScatterComponent's list
struct FCommandTestMesh final
{
    /** How often it is picked */
    MPROPERTY(EditAnywhere, ClampMin(0.0f))
    float Weight = 1.0f;
};

// A component with a list of structs and a list of numbers
struct FCommandTestScatterComponent final
{
    /** The kinds of mesh */
    MPROPERTY(EditAnywhere)
    TArray<FCommandTestMesh> Meshes;

    /** Some sizes, in centimeters */
    MPROPERTY(EditAnywhere)
    TArray<float> Sizes = {1.0f, 2.0f};
};

TEST_CASE("property.set reaches an element of a list by its index, sets a whole list, and each undoes")
{
    FCommandTestWorld Test;
    Test.Types.Register<FCommandTestScatterComponent>();
    const MEntity Scatter = Test.RunEntity("entity.create --name=Scatter");
    Test.Run("component.add --component=CommandTestScatter");
    Test.Run("property.set --path=CommandTestScatter.Meshes --value=[{}, { Weight = 3.0 }]");
    REQUIRE(Scatter.Get<FCommandTestScatterComponent>().Meshes.Num() == 2);
    CHECK(Scatter.Get<FCommandTestScatterComponent>().Meshes[1].Weight == 3.0f);

    Test.Run("property.set --path=CommandTestScatter.Meshes[1].Weight --value=5");
    CHECK(Scatter.Get<FCommandTestScatterComponent>().Meshes[1].Weight == 5.0f);
    Test.Run("property.set --path=CommandTestScatter.Sizes[0] --value=7");
    CHECK(Scatter.Get<FCommandTestScatterComponent>().Sizes[0] == 7.0f);
    CHECK(Test.Fail("property.set --path=CommandTestScatter.Meshes[1].Weight --value=-1").Contains("at least 0"));
    CHECK(Test.Fail("property.set --path=CommandTestScatter.Meshes[4].Weight --value=1").Contains("no element 4"));
    CHECK(Test.Fail("property.set --path=CommandTestScatter.Meshes[x].Weight --value=1").Contains("in brackets"));
    CHECK(Test.Fail("property.reset --path=CommandTestScatter.Sizes[0]").Contains("reset the whole list"));

    REQUIRE(Test.Transactions.Undo());
    CHECK(Scatter.Get<FCommandTestScatterComponent>().Sizes[0] == 1.0f);
    REQUIRE(Test.Transactions.Undo());
    CHECK(Scatter.Get<FCommandTestScatterComponent>().Meshes[1].Weight == 3.0f);
    REQUIRE(Test.Transactions.Undo());
    CHECK(Scatter.Get<FCommandTestScatterComponent>().Meshes.IsEmpty());
    Test.Run("property.set --path=CommandTestScatter.Sizes --value=[4.0]");
    Test.Run("property.reset --path=CommandTestScatter.Sizes");
    CHECK(Scatter.Get<FCommandTestScatterComponent>().Sizes == TArray<float>{1.0f, 2.0f});
}

TEST_CASE("A generated child stays out of undo, duplication and the saved objects, and its source's edits undo")
{
    FCommandTestWorld Test;
    const MEntity Source = Test.RunEntity("entity.create --name=Source");
    const MEntity Generated = Test.World->CreateEntity("Generated");
    Generated.Add<FGeneratedComponent>();
    Generated.Add<FTransformComponent>();
    Generated.SetParent(Source);

    // An edit of the source keeps only the source: the generated child is neither captured nor given an id
    Test.Run("property.set --entity=Source --path=Transform.Local.Location --value=[1, 2, 3]");
    CHECK_FALSE(Generated.GetId().IsValid());
    CHECK_FALSE(FScene::GetObjectEntities(*Test.World).Contains(Generated));
    REQUIRE(Test.Transactions.Undo());
    CHECK(Source.Get<FTransformComponent>().Local.Location == FVector{});
    CHECK(Generated.IsValid());
    CHECK(!Test.World->FindStaleTransform().IsValid());

    CHECK(Test.Fail(FString::Format("entity.duplicate --entity={}", FWorldCommands::GetReference(Generated)))
            .Contains("made by a subsystem"));
    Test.Run("edit.copy --entities=Source");
    CHECK(Test.Run("edit.paste").Message == "Pasted 1 entity.");
}

TEST_CASE("mesh.addparts gives a mesh's entity a child for each part, at its rest place, once, and undoes")
{
    // An antenna made in code: a body, a mount part, a bolt under it and a dish part on the bolt
    const FString Project =
        FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("EngineTests-{}", FGuid::NewGuid()));
    REQUIRE(FFileSystem::CreateDirectories(Project).IsOk());
    TUniquePtr<MAssetRegistry> Registry = MAssetRegistry::Create(Project, FTestRegistries::GetLinked().Get<MAssetKinds>()).StealValue();
    MAssetLoader Meshes(*Registry, nullptr);
    FMeshData Antenna;
    Antenna.Vertices = {
        {.Position = {0.0f, 0.0f, 0.0f}}, {.Position = {100.0f, 0.0f, 0.0f}}, {.Position = {0.0f, 100.0f, 0.0f}}};
    Antenna.Indices = {0, 1, 2};
    Antenna.Sections = {{.FirstIndex = 0, .IndexCount = 3}};
    Antenna.Nodes = {{.Name = "Base"},
        {.Name = "PART_Mount", .Transform = {{0.0f, 0.0f, 100.0f}, FQuat::Identity(), FVector::One()}},
        {.Name = "Bolt", .Parent = 1, .Transform = {{10.0f, 0.0f, 0.0f}, FQuat::Identity(), FVector::One()}},
        {.Name = "PART_Dish", .Parent = 2, .Transform = {{0.0f, 0.0f, 50.0f}, FQuat::Identity(), FVector::One()}}};
    Antenna.Parts = {{.Node = 1}, {.Node = 3, .Parent = 0}};
    const FAssetId AntennaId = FAssetId::New();
    Meshes.AddMeshData(AntennaId, MoveTemp(Antenna));

    TUniquePtr<MWorld> World = MWorld::Create();
    MComponentRegistry Types;
    MTransactions Transactions{*World, Types};
    MCommands Commands{Transactions};
    FWorldCommands::Register(Commands, {.Types = &Types, .Meshes = &Meshes});
    const MEntity Owner = World->CreateEntity("Antenna");
    Owner.SetId(FEntityId::New());
    Owner.Add<FTransformComponent>();
    Owner.Add<FStaticMeshComponent>({.Mesh = AntennaId, .Tint = FColor::FromHex(0xFF0000)});
    const MEntity Rock = World->CreateEntity("Rock");
    Rock.Add<FTransformComponent>();
    CHECK(Commands.RunLine("mesh.addparts --entity=Rock", EChangeSource::Console).IsError());

    // One child per part, the dish under the mount, each placed relative to its parent and drawing its part
    REQUIRE(Commands.RunLine("mesh.addparts --entity=Antenna", EChangeSource::Console).IsOk());
    REQUIRE(Owner.GetChildren().Num() == 1);
    const MEntity Mount = Owner.GetChildren()[0];
    CHECK(Mount.GetName() == "Mount");
    CHECK(Mount.Get<FStaticMeshComponent>().Part == "PART_Mount");
    CHECK(Mount.Get<FStaticMeshComponent>().Mesh == AntennaId);
    CHECK(Mount.Get<FStaticMeshComponent>().Tint == FColor::FromHex(0xFF0000));
    CHECK(Mount.Get<FTransformComponent>().Local.Location.Equals({0.0f, 0.0f, 100.0f}));
    REQUIRE(Mount.GetChildren().Num() == 1);
    const MEntity Dish = Mount.GetChildren()[0];
    CHECK(Dish.Get<FStaticMeshComponent>().Part == "PART_Dish");
    CHECK(Dish.Get<FTransformComponent>().Local.Location.Equals({10.0f, 0.0f, 50.0f}));

    // A second run finds every part drawn; undo takes the children away
    const TResult<FCommandResult> Again = Commands.RunLine("mesh.addparts --entity=Antenna", EChangeSource::Console);
    REQUIRE(Again.IsOk());
    CHECK(Again->Message.Contains("already"));
    CHECK(World->GetEntityCount() == 4);
    while (Transactions.Undo())
    {
    }
    CHECK(World->GetEntityCount() == 2);
    CHECK(Owner.GetChildren().IsEmpty());
    (void)FFileSystem::DeleteDirectoryRecursively(Project);
}
