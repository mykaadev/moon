#include "Modules/FTestRegistries.h"
#include "Modules/MRegistries.h"
#include "UI/MUIPanelRegistry.h"

#include <doctest/doctest.h>

TEST_CASE("Panels open by default until the user's saved choice says otherwise")
{
    MUIPanelRegistry First;
    First.Register({.Id = "Stats", .Title = "Stats", .bOpenByDefault = true});
    First.Register({.Id = "Log", .Title = "Log", .bOpenByDefault = false});
    CHECK(First.IsOpen("Stats"));
    CHECK_FALSE(First.IsOpen("Log"));

    // The user closes Stats and opens Log; the next run restores that
    First.SetOpen("Stats", false);
    First.SetOpen("Log", true);
    const FUIPanelState Saved = First.SaveState();

    MUIPanelRegistry Next;
    Next.LoadState(Saved);
    Next.Register({.Id = "Stats", .Title = "Stats", .bOpenByDefault = true});
    Next.Register({.Id = "Log", .Title = "Log", .bOpenByDefault = false});
    Next.Register({.Id = "New", .Title = "New", .bOpenByDefault = true});
    CHECK_FALSE(Next.IsOpen("Stats"));
    CHECK(Next.IsOpen("Log"));
    CHECK(Next.IsOpen("New"));
}

TEST_CASE("A panel that registers again keeps the state it had")
{
    MUIPanelRegistry Registry;
    Registry.Register({.Id = "Game.Debug", .Title = "Debug", .bOpenByDefault = true});
    Registry.SetOpen("Game.Debug", false);
    Registry.Unregister("Game.Debug");
    CHECK_FALSE(Registry.IsOpen("Game.Debug"));
    CHECK(Registry.GetPanels().IsEmpty());

    Registry.Register({.Id = "Game.Debug", .Title = "Debug", .bOpenByDefault = true});
    CHECK_FALSE(Registry.IsOpen("Game.Debug"));

    // Saving keeps the state of panels that are not registered at the moment
    Registry.Unregister("Game.Debug");
    CHECK(Registry.SaveState().Closed.Contains(FString("Game.Debug")));
}

TEST_CASE("The UI module makes the panel registry, which takes panels after the freeze, owned by the program")
{
    const TUniquePtr<MRegistries> Registries = FTestRegistries::MakeWithLinkedModules();
    REQUIRE(Registries->IsFrozen());

    MUIPanelRegistry& Panels = Registries->Get<MUIPanelRegistry>();
    Panels.Register({.Id = "Game.Debug", .Title = "Debug", .bOpenByDefault = true});
    CHECK(Panels.IsOpen("Game.Debug"));
    CHECK(Panels.Find("Game.Debug")->Module == "Program");
}

TEST_CASE("A panel's Create runs once, and again after it registers anew")
{
    MUIPanelRegistry Registry;
    int32 Created = 0;
    Registry.Register({.Id = "Game.Map", .Title = "Map", .Create = [&Created]()
    {
        ++Created;
    }});
    CHECK(Created == 0);
    Registry.CreateOnce("Game.Map");
    Registry.CreateOnce("Game.Map");
    CHECK(Created == 1);
    CHECK(Registry.Find("Game.Map")->bCreated);

    Registry.Unregister("Game.Map");
    Registry.Register({.Id = "Game.Map", .Title = "Map", .Create = [&Created]()
    {
        ++Created;
    }});
    Registry.CreateOnce("Game.Map");
    CHECK(Created == 2);
    Registry.CreateOnce("Missing");
}

TEST_CASE("The registry keeps its own copy of a panel id read at runtime")
{
    MUIPanelRegistry Registry;
    {
        const FString Read("Game.Inventory");
        Registry.Register({.Id = FName::FromRuntime(Read), .Title = "Inventory"});
    }
    const FUIPanel* const Panel = Registry.Find("game.inventory");
    REQUIRE(Panel != nullptr);
    CHECK(Panel->Desc.Id.GetText() == "Game.Inventory");

    // A kept id has the first spelling seen, whatever the letter case asked with
    const FString Other("GAME.INVENTORY");
    CHECK(Registry.KeepId(FName::FromRuntime(Other)).GetText() == "Game.Inventory");
}
