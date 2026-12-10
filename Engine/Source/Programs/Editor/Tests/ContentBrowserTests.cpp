#include "Common/Library/FAssetPlacement.h"
#include "Components/Data/Components.h"
#include "ContentBrowserPanel/Library/FContentBrowser.h"
#include "Flipbooks/Components/FlipbookComponents.h"
#include "World/MWorld.h"

#include <doctest/doctest.h>

TEST_CASE("Browse to Asset finds an entity's prefab first, then its mesh, sprite or flipbook, and nothing without one")
{
    const TUniquePtr<MWorld> World = MWorld::Create();
    const FAssetId Crate = FAssetId::New();
    const FAssetId Rover = FAssetId::New();
    const FAssetId Regolith = FAssetId::New();
    const FAssetId Blink = FAssetId::New();

    const MEntity Part = World->CreateEntity("Crate 2");
    Part.Add<FPrefabLinkComponent>({.Prefab = Crate});
    Part.Add<FStaticMeshComponent>({.Mesh = Rover});
    const MEntity Parked = World->CreateEntity("Parked Rover");
    Parked.Add<FStaticMeshComponent>({.Mesh = Rover});
    const MEntity Ground = World->CreateEntity("Ground");
    Ground.Add<FSpriteComponent>({.Texture = Regolith});
    const MEntity Light = World->CreateEntity("Beacon");
    Light.Add<FFlipbookComponent>({.Flipbook = Blink});
    const MEntity Empty = World->CreateEntity("Empty");

    CHECK(FAssetPlacement::FindAssetOf(Part).GetValue() == Crate);
    CHECK(FAssetPlacement::FindAssetOf(Parked).GetValue() == Rover);
    CHECK(FAssetPlacement::FindAssetOf(Ground).GetValue() == Regolith);
    CHECK(FAssetPlacement::FindAssetOf(Light).GetValue() == Blink);
    CHECK(FAssetPlacement::FindAssetOf(Empty).GetError().Message == "Empty has no asset.");
    CHECK(FAssetPlacement::FindAssetOf(MEntity()).GetError().Message == "Select an entity first.");
}

TEST_CASE("The Content Browser records each jump as a Back step, and Forward returns to where Back left")
{
    FContentBrowserData Data;
    const FAssetId Rover = FAssetId::New();
    const FAssetId Crate = FAssetId::New();
    CHECK_FALSE(FContentBrowser::CanGoBack(Data));

    // A folder, then a jump to an asset in another, which scrolls to it once
    FContentBrowser::ShowFolder(Data, "Props");
    FContentBrowser::ShowPlace(Data, {.Folder = FString("Meshes"), .Selected = Rover});
    CHECK(Data.Folder == "Meshes");
    CHECK(Data.Selected == Rover);
    CHECK(FContentBrowser::TakeReveal(Data, {.Id = Rover}));
    CHECK_FALSE(FContentBrowser::TakeReveal(Data, {.Id = Rover}));

    // The same place again records nothing
    FContentBrowser::ShowPlace(Data, {.Folder = FString("Meshes"), .Selected = Rover});
    CHECK(Data.BackPlaces.Num() == 2);

    FContentBrowser::GoBack(Data);
    CHECK(Data.Folder == "Props");
    CHECK_FALSE(Data.Selected.IsValid());
    FContentBrowser::GoBack(Data);
    CHECK(Data.Folder.IsEmpty());
    CHECK_FALSE(FContentBrowser::CanGoBack(Data));

    FContentBrowser::GoForward(Data);
    FContentBrowser::GoForward(Data);
    CHECK(Data.Folder == "Meshes");
    CHECK(Data.Selected == Rover);
    CHECK_FALSE(FContentBrowser::CanGoForward(Data));

    // A new step after going back forgets the way forward
    FContentBrowser::GoBack(Data);
    FContentBrowser::ShowPlace(Data, {.Folder = FString("Prefabs"), .Selected = Crate});
    CHECK_FALSE(FContentBrowser::CanGoForward(Data));
    FContentBrowser::GoBack(Data);
    CHECK(Data.Folder == "Props");
}

TEST_CASE("Moving to a folder in the Content Browser keeps the selection but never scrolls to it later")
{
    FContentBrowserData Data;
    const FAssetId Rover = FAssetId::New();
    FContentBrowser::ShowPlace(Data, {.Folder = FString("Meshes"), .Selected = Rover});
    CHECK(FContentBrowser::TakeReveal(Data, {.Id = Rover}));
    FContentBrowser::ShowFolder(Data, "Props");
    CHECK(Data.Selected == Rover);
    CHECK_FALSE(FContentBrowser::TakeReveal(Data, {.Id = Rover}));

    // Back scrolls to the asset it returns to
    FContentBrowser::GoBack(Data);
    CHECK(Data.Folder == "Meshes");
    CHECK(FContentBrowser::TakeReveal(Data, {.Id = Rover}));
}
