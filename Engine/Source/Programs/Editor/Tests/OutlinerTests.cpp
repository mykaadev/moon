#include "Common/Library/FAssetThumbnails.h"
#include "Common/Library/FEntityIcons.h"
#include "Components/Data/Components.h"
#include "OutlinerPanel/Library/FOutliner.h"
#include "OutlinerPanel/Library/FOutlinerSteps.h"
#include "Terrain/Components/TerrainComponents.h"
#include "UI/Widgets/SUI.h"
#include "World/MWorld.h"

#include <doctest/doctest.h>

TEST_CASE("The Outliner unfolds the way to an entity selected elsewhere once, and scrolls to its line")
{
    // Props holds Stack, whose child is Crate; Lamp is a root outside any folder. Both Props and Stack start folded
    const TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Stack = World->CreateEntity("Stack");
    Stack.SetFolder("Props");
    const MEntity Crate = World->CreateEntity("Crate");
    REQUIRE(Crate.SetParent(Stack));
    const MEntity Lamp = World->CreateEntity("Lamp");
    FOutlinerData Data;
    Data.FoldedFolders.Add("Props");
    Data.FoldedEntities.Add(Stack.GetNumber());

    // The rows sorted by name, as the shown world gives them
    const auto Gather = [&]()
    {
        FOutlinerList List;
        for (const MEntity Entity : {Crate, Lamp, Stack})
        {
            List.Rows.Add({.Entity = Entity, .Parent = Entity.GetParent(), .Kind = "Entity"});
        }
        FOutlinerSteps::LinkRows(List);
        List.Folders = FOutlinerSteps::GetRootFolders(List);
        FOutliner::BuildLines(Data, List);
        return List;
    };

    // Folded, the list shows the folder and Lamp, and Crate has no line to scroll to
    Data.List = Gather();
    REQUIRE(Data.List.Lines.Num() == 2);
    CHECK(Data.List.Lines[0].bFolder);
    CHECK(FOutliner::FindLine(Data.List, Lamp) == 1);
    CHECK(FOutliner::FindLine(Data.List, Crate) == IndexNone);

    // Revealing Crate unfolds its parent and its root's folder: Props, Stack, Crate, then Lamp
    FOutliner::UnfoldTo(Data, Crate);
    Data.List = Gather();
    REQUIRE(Data.List.Lines.Num() == 4);
    const int32 Line = FOutliner::FindLine(Data.List, Crate);
    REQUIRE(Line == 2);
    CHECK(Data.List.Lines[Line].Depth == 2);
    CHECK(FOutliner::FindLine(Data.List, Stack) == 1);
    CHECK(Data.List.Lines[1].bHasChildren);

    // The line scrolls into view once, when it is drawn
    Data.RevealLine = Line;
    CHECK_FALSE(FOutliner::TakeReveal(Data, 1));
    CHECK(FOutliner::TakeReveal(Data, Line));
    CHECK_FALSE(FOutliner::TakeReveal(Data, Line));

    // Collapse All folds them again
    FOutlinerSteps::FoldAll(Data);
    CHECK(Data.FoldedFolders.Contains(FString("Props")));
    CHECK(Data.FoldedEntities.Contains(Stack.GetNumber()));
    Data.List = Gather();
    CHECK(Data.List.Lines.Num() == 2);
}

TEST_CASE("The Outliner shows the eye and the label only, until the Type or Id column is added")
{
    const FOutlinerData Data;
    CHECK_FALSE(FOutliner::AreTypesShown(Data));
    CHECK_FALSE(FOutliner::AreIdsShown(Data));
}

// Base holds Mount, whose child is Dish, all in the folder Site; Lamp is a root outside any folder
class FRevealTestScene final
{
public: // Functions
    FRevealTestScene()
    {
        Base.SetFolder("Site");
        REQUIRE(Mount.SetParent(Base));
        REQUIRE(Dish.SetParent(Mount));
    }

    /** The list as the shown world gives it, sorted by name, with Data's folds */
    FOutlinerList Gather(const FOutlinerData& Data) const
    {
        FOutlinerList List;
        for (const MEntity Entity : {Base, Dish, Lamp, Mount})
        {
            List.Rows.Add({.Entity = Entity, .Parent = Entity.GetParent(), .Kind = "Entity", .bMatches = true});
        }
        FOutlinerSteps::LinkRows(List);
        if (Data.bShowFolders && FOutliner::IsTree(Data))
        {
            List.Folders = FOutlinerSteps::GetRootFolders(List);
        }
        FOutliner::BuildLines(Data, List);
        return List;
    }

public: // Variables
    TUniquePtr<MWorld> World = MWorld::Create();
    MEntity Base = World->CreateEntity("Base");
    MEntity Mount = World->CreateEntity("Mount");
    MEntity Dish = World->CreateEntity("Dish");
    MEntity Lamp = World->CreateEntity("Lamp");
};

TEST_CASE("The Outliner follows each selection change once, but not its own clicks, and keeps folds made after")
{
    FRevealTestScene Scene;
    FOutlinerData Data;
    Data.List = Scene.Gather(Data);
    FOutlinerSteps::FoldAll(Data);

    // A click on the Outliner's rows records its change, so the list does not move
    Data.SeenSelection = 1;
    CHECK_FALSE(FOutliner::Follow(Data, 1, Scene.Dish));
    CHECK(Data.FoldedEntities.Contains(Scene.Mount.GetNumber()));

    // A change made elsewhere unfolds the way to the primary entity, once
    CHECK(FOutliner::Follow(Data, 2, Scene.Dish));
    CHECK_FALSE(Data.FoldedEntities.Contains(Scene.Mount.GetNumber()));
    CHECK_FALSE(Data.FoldedEntities.Contains(Scene.Base.GetNumber()));
    CHECK_FALSE(Data.FoldedFolders.Contains(FString("Site")));
    Data.List = Scene.Gather(Data);
    CHECK(FOutliner::FindSelectionLine(Data.List, Scene.Dish, {}) == 3);

    // The user folds Mount again; the same change does not undo it on the next frame
    FOutliner::ToggleFolded(Data, Scene.Mount);
    CHECK_FALSE(FOutliner::Follow(Data, 2, Scene.Dish));
    CHECK(Data.FoldedEntities.Contains(Scene.Mount.GetNumber()));
}

TEST_CASE("The Outliner keeps the user's folds while a search flattens the list, or folders are hidden")
{
    FRevealTestScene Scene;
    FOutlinerData Data;
    Data.List = Scene.Gather(Data);
    FOutlinerSteps::FoldAll(Data);

    // While searching, the list is flat: the change is taken, nothing unfolds
    Data.Search = "Dish";
    CHECK(FOutliner::Follow(Data, 1, Scene.Dish));
    CHECK(Data.FoldedEntities.Contains(Scene.Mount.GetNumber()));
    CHECK(Data.FoldedFolders.Contains(FString("Site")));

    // With folders hidden, the parents unfold and the hidden folder stays folded
    Data.Search.Clear();
    Data.bShowFolders = false;
    CHECK(FOutliner::Follow(Data, 2, Scene.Dish));
    CHECK_FALSE(Data.FoldedEntities.Contains(Scene.Mount.GetNumber()));
    CHECK(Data.FoldedFolders.Contains(FString("Site")));
}

TEST_CASE("A selected folder's line is the one to reveal when no entity is selected")
{
    FRevealTestScene Scene;
    FOutlinerData Data;
    Data.List = Scene.Gather(Data);
    CHECK(FOutliner::FindSelectionLine(Data.List, {}, "Site") == 0);
    CHECK(FOutliner::FindSelectionLine(Data.List, Scene.Lamp, "Site") == FOutliner::FindLine(Data.List, Scene.Lamp));
    CHECK(FOutliner::FindSelectionLine(Data.List, {}, "Gone") == IndexNone);
}

TEST_CASE("Collapse All folds every parent and folder, and is unavailable while a search flattens the list")
{
    FRevealTestScene Scene;
    FOutlinerData Data;
    Data.bShowFolders = false;
    Data.List = Scene.Gather(Data);
    FOutlinerSteps::FoldAll(Data);
    CHECK(Data.FoldedFolders.Contains(FString("Site")));
    CHECK(Data.FoldedEntities.Num() == 2);

    // Showing the folders again, the list holds only the folded folder and Lamp
    Data.bShowFolders = true;
    Data.List = Scene.Gather(Data);
    CHECK(Data.List.Lines.Num() == 2);

    Data.Search = "Dish";
    for (const FMenuItem& Item : FOutliner::BuildMoreMenu(Data))
    {
        if (Item.Label == "Collapse All" || Item.Label == "Expand All")
        {
            CHECK_FALSE(Item.bEnabled);
        }
    }
}

TEST_CASE("A Shift range takes the entities' lines between the two, skipping folder lines, the clicked one last")
{
    FRevealTestScene Scene;
    FOutlinerData Data;
    Data.List = Scene.Gather(Data);

    // Lines: Site, Base, Mount, Dish, Lamp
    const TArray<MEntity> Range = FOutliner::GetRange(Data.List, Scene.Lamp, Scene.Base);
    REQUIRE(Range.Num() == 4);
    CHECK(Range[0] == Scene.Mount);
    CHECK(Range[1] == Scene.Dish);
    CHECK(Range[2] == Scene.Lamp);
    CHECK(Range[3] == Scene.Base);
    CHECK(FOutliner::GetRange(Data.List, {}, Scene.Dish).Num() == 1);
}

TEST_CASE("An entity's kind comes from its main component, and its name, icon and color from the kind")
{
    const TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Sun = World->CreateEntity("Sun");
    Sun.Add<FDirectionalLightComponent>();
    const MEntity Sky = World->CreateEntity("Sky");
    Sky.Add<FSkyLightComponent>();
    const MEntity Lamp = World->CreateEntity("Lamp");
    Lamp.Add<FPointLightComponent>();
    const MEntity Spot = World->CreateEntity("Spot");
    Spot.Add<FSpotLightComponent>();
    const MEntity Camera = World->CreateEntity("Camera");
    Camera.Add<FCameraComponent>();
    const MEntity Ground = World->CreateEntity("Ground");
    Ground.Add<FTerrainComponent>();
    const MEntity Rock = World->CreateEntity("Rock");
    Rock.Add<FStaticMeshComponent>();
    const MEntity Scatter = World->CreateEntity("Scatter");
    Scatter.Add<FScatterComponent>();
    const MEntity Area = World->CreateEntity("Area");
    Area.Add<FAreaComponent>();
    const MEntity Sprite = World->CreateEntity("Sprite");
    Sprite.Add<FSpriteComponent>();
    const MEntity Empty = World->CreateEntity("Empty");

    // A light that also draws a mesh is a light; an instance's root is a prefab, its part is what it holds
    const MEntity LitRock = World->CreateEntity("LitRock");
    LitRock.Add<FStaticMeshComponent>();
    LitRock.Add<FPointLightComponent>();
    const MEntity Crate = World->CreateEntity("Crate");
    Crate.Add<FPrefabLinkComponent>();
    Crate.Add<FPointLightComponent>();
    const MEntity Part = World->CreateEntity("Part");
    Part.Add<FPrefabLinkComponent>({.Path = "1"});
    Part.Add<FStaticMeshComponent>();

    const FUIColors& Colors = SUI::GetStyle().Colors;
    const struct
    {
        MEntity Entity;
        EEntityKind Kind;
        FStringView Name;
        EUIIcon Icon;
        FColor Color;
    } Cases[] = {
        {Sun, EEntityKind::Light, "Light", EUIIcon::Entity, Colors.EntityLight},
        {Sky, EEntityKind::Light, "Light", EUIIcon::Entity, Colors.EntityLight},
        {Lamp, EEntityKind::Light, "Light", EUIIcon::Entity, Colors.EntityLight},
        {Spot, EEntityKind::Light, "Light", EUIIcon::Entity, Colors.EntityLight},
        {Camera, EEntityKind::Camera, "Camera", EUIIcon::Scene, Colors.EntityCamera},
        {Ground, EEntityKind::Terrain, "Terrain", EUIIcon::Entity, Colors.EntityTerrain},
        {Rock, EEntityKind::Mesh, "Mesh", EUIIcon::Entity, FAssetThumbnails::GetTypeColor(EAssetType::Mesh)},
        {Scatter, EEntityKind::Mesh, "Mesh", EUIIcon::Entity, FAssetThumbnails::GetTypeColor(EAssetType::Mesh)},
        {Area, EEntityKind::Area, "Area", EUIIcon::Entity, Colors.EntityArea},
        {Sprite, EEntityKind::Sprite, "Sprite", EUIIcon::Sprite, Colors.EntityOther},
        {Empty, EEntityKind::Entity, "Entity", EUIIcon::Entity, Colors.EntityOther},
        {LitRock, EEntityKind::Light, "Light", EUIIcon::Entity, Colors.EntityLight},
        {Crate, EEntityKind::Prefab, "Prefab", EUIIcon::Prefab, FAssetThumbnails::GetTypeColor(EAssetType::Prefab)},
        {Part, EEntityKind::Mesh, "Mesh", EUIIcon::Entity, FAssetThumbnails::GetTypeColor(EAssetType::Mesh)},
    };
    for (const auto& Case : Cases)
    {
        CHECK(FEntityIcons::GetKind(Case.Entity) == Case.Kind);
        CHECK(FEntityIcons::GetName(Case.Kind) == Case.Name);
        CHECK(FEntityIcons::GetIcon(Case.Entity) == Case.Icon);
        CHECK(FEntityIcons::GetColor(Case.Entity) == Case.Color);
    }

    // Every kind has its own name, which the Type column and the kind filter show
    for (const EEntityKind Kind : FEntityIcons::Kinds)
    {
        for (const EEntityKind Other : FEntityIcons::Kinds)
        {
            CHECK((Kind == Other) == (FEntityIcons::GetName(Kind) == FEntityIcons::GetName(Other)));
        }
    }
}
