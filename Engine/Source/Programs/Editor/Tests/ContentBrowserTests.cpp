#include "Components/Data/Components.h"
#include "ContentBrowserPanel/Library/FContentBrowser.h"
#include "Flipbooks/Components/FlipbookComponents.h"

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

    CHECK(FContentBrowser::FindAssetOf(Part) == Crate);
    CHECK(FContentBrowser::FindAssetOf(Parked) == Rover);
    CHECK(FContentBrowser::FindAssetOf(Ground) == Regolith);
    CHECK(FContentBrowser::FindAssetOf(Light) == Blink);
    CHECK_FALSE(FContentBrowser::FindAssetOf(Empty).IsValid());
    CHECK_FALSE(FContentBrowser::FindAssetOf(MEntity()).IsValid());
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
