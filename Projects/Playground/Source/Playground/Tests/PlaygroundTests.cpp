#include "Assets/MAssetLoader.h"
#include "Assets/MAssetRegistry.h"
#include "Assets/MAssetTypes.h"
#include "Cart/MCart.h"
#include "Characters/MCharacter.h"
#include "Characters/MPlayerControl.h"
#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "FileSystem/Library/FPath.h"
#include "Modules/FTestRegistries.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "Physics3D/Components/Physics3DComponents.h"
#include "Platform/Library/FPlatformPaths.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Round/MRound.h"
#include "Scenes/Library/FScene.h"
#include "Seats/MSeat.h"
#include "World/FWorldAssetTypes.h"
#include "World/MSession.h"
#include "World/MWorld.h"

#include <doctest/doctest.h>

/** The length of a fixed step, in seconds */
static constexpr float StepTime = 1.0f / 60.0f;

// The valley in a world without a window, played through the same functions as by the player
class FValleyTest final
{
public: // Functions
    /** Loads the valley as the game does, and lets it settle */
    FValleyTest()
    {
        const FString Content = FPath::Combine(FPlatformPaths::GetExecutableDirectory(), "../../Content");
        TResult<TUniquePtr<MAssetRegistry>> Created = MAssetRegistry::Create(Content, Registries->GetRegistry<MAssetTypes>(), MModule::GetContentFolders());
        REQUIRE(Created.IsOk());
        Assets = Created.StealValue();
        Loader = MakeUnique<MAssetLoader>(*Assets, nullptr);
        Session.Seed(*Assets);
        Session.Seed(Types);
        Session.Seed(*Loader);
        MPrefabLibrary& Prefabs = Session.AddSubsystem<MPrefabLibrary>(EFramePhase::BeforeRender);
        Session.Start();
        World = MWorld::Create(&Types, EWorldType::Game, &Session);
        const TResult<FAssetEntry> Valley = Assets->Resolve("Scenes/Valley", FWorldAssetTypes::Scene);
        REQUIRE(Valley.IsOk());
        REQUIRE(FScene::Load(*World, Types, FScene::GetEntitiesDirectory(*Assets, *Valley), &Prefabs).IsOk());
        Round = World->FindSubsystem<MRound>();
        REQUIRE(Round != nullptr);
        Step();
        const MPlayerControl* const Control = MPlayerControl::FindPlayer(*World);
        REQUIRE(Control != nullptr);
        Player = Control->GetEntity();
        Character = Player.FindBehavior<MCharacter>();
        REQUIRE(Character != nullptr);
    }

    /** Takes one step, as the game takes them */
    void Step()
    {
        World->FixedUpdate(StepTime);
        World->Update(StepTime);
    }

    /** Steps until IsDone returns true. False when that takes longer than Seconds */
    template <typename PredicateType>
    [[nodiscard]] bool StepUntil(PredicateType&& IsDone, float Seconds)
    {
        for (float Time = 0.0f; Time < Seconds; Time += StepTime)
        {
            if (IsDone())
            {
                return true;
            }
            Step();
        }
        return IsDone();
    }

    /** Walks straight to each point along the ground, in centimeters. False when the player gets stuck */
    [[nodiscard]] bool Walk(const TArray<FVector2>& Points)
    {
        for (const FVector2& Point : Points)
        {
            const auto WalkOn = [this, &Point]()
            {
                const FVector Place = GetPlace(Player);
                const FVector Way(Point.X - Place.X, Point.Y - Place.Y, 0.0f);
                const bool bThere = Way.Length() < 25.0f;
                Character->Move(bThere ? FVector::Zero() : Way.GetSafeNormal());
                return bThere;
            };
            if (!StepUntil(WalkOn, 20.0f))
            {
                const FVector Place = GetPlace(Player);
                MESSAGE("Stuck at (", Place.X, ", ", Place.Y, ", ", Place.Z, ") on the way to (", Point.X, ", ", Point.Y, ")");
                return false;
            }
        }
        return true;
    }

    /** Drives Cart to Point, in centimeters, until Coins are found; false when it fails */
    [[nodiscard]] bool DriveTo(MCart& Cart, const FVector2& Point, int32 Coins)
    {
        const auto DriveOn = [this, &Cart, &Point, Coins]()
        {
            const FTransform Place = Cart.GetEntity().ComputeWorldTransform();
            const FVector Way = Place.Rotation.Inverse().RotateVector(FVector(Point.X, Point.Y, Place.Location.Z) - Place.Location);
            Cart.Drive(0.6f, FMath::Atan2(Way.Y, Way.X) * 2.0f);
            return Round->GetCollectedCount() >= Coins || Way.Length() < 150.0f;
        };
        return StepUntil(DriveOn, 20.0f);
    }

    /** The world place of Entity */
    [[nodiscard]] static FVector GetPlace(MEntity Entity) { return Entity.ComputeWorldTransform().Location; }

public: // Variables
    /** The registries that the linked modules filled */
    TUniquePtr<MRegistries> Registries = FTestRegistries::MakeWithLinkedModules();

    /** The types of the game */
    MComponentRegistry& Types = Registries->GetRegistry<MComponentRegistry>();

    /** The content of the project */
    TUniquePtr<MAssetRegistry> Assets;

    /** The meshes and heights of the colliders */
    TUniquePtr<MAssetLoader> Loader;

    /** The services of the world */
    MSession Session;

    /** The world with the valley */
    TUniquePtr<MWorld> World;

    /** The round in it */
    MRound* Round = nullptr;

    /** The player */
    MEntity Player;

    /** The character of the player */
    MCharacter* Character = nullptr;
};

TEST_CASE("The valley can be played from the start to the finish")
{
    FValleyTest Test;
    const MRound& Round = *Test.Round;
    CHECK(Round.GetCoinCount() == 6);
    CHECK(Round.GetCollectedCount() == 0);

    // The store room: the crate on the plate opens the door, and holds it open
    const MEntity Door = Test.World->FindEntity("Store Door");
    const float Shut = FValleyTest::GetPlace(Door).Z;
    CHECK(Test.Walk({FVector2(-1700.0f, 1100.0f), FVector2(-500.0f, 1100.0f), FVector2(-350.0f, 1700.0f)}));
    CHECK(FValleyTest::GetPlace(Door).Z == doctest::Approx(Shut));
    CHECK(Test.Walk({FVector2(60.0f, 1700.0f), FVector2(0.0f, 1450.0f), FVector2(600.0f, 1450.0f),
        FVector2(620.0f, 1700.0f), FVector2(1100.0f, 1700.0f)}));
    CHECK(FValleyTest::GetPlace(Door).Z < Shut - 200.0f);
    CHECK_MESSAGE(Round.GetCollectedCount() == 1, "The coin of the store room");

    // The hut: the door turns on its hinge
    CHECK(Test.Walk({FVector2(600.0f, 1700.0f), FVector2(600.0f, 1150.0f), FVector2(-1000.0f, 1150.0f)}));
    CHECK(Round.GetHint() == "Walk against the door to push it open.");
    CHECK(Test.Walk({FVector2(-1000.0f, 1760.0f)}));
    CHECK_MESSAGE(Round.GetCollectedCount() == 2, "The coin of the hut");

    // The climb: up the stairs, over the gap on the platform, and down the ramp
    CHECK(Test.Walk({FVector2(-1000.0f, 1150.0f), FVector2(-500.0f, 900.0f), FVector2(-500.0f, -300.0f),
        FVector2(-1350.0f, -900.0f), FVector2(-1350.0f, -1300.0f), FVector2(-290.0f, -1300.0f)}));
    const MEntity Platform = Test.World->FindEntity("Platform");
    const auto IsPlatformHere = [&Platform]()
    {
        return FValleyTest::GetPlace(Platform).X < -85.0f;
    };
    const auto IsPlatformThere = [&Platform]()
    {
        return FValleyTest::GetPlace(Platform).X > 345.0f;
    };
    CHECK(Test.StepUntil(IsPlatformThere, 10.0f));
    CHECK(Test.StepUntil(IsPlatformHere, 10.0f));
    CHECK(Test.Walk({FVector2(-90.0f, -1300.0f)}));
    CHECK(Test.StepUntil(IsPlatformThere, 10.0f));
    CHECK(Test.Walk({FVector2(900.0f, -1300.0f)}));
    CHECK_MESSAGE(Round.GetCollectedCount() == 3, "The coin of the climb");

    // The pad does nothing yet
    CHECK(Test.Walk({FVector2(800.0f, -1200.0f), FVector2(800.0f, -600.0f), FVector2(400.0f, 0.0f), FVector2(0.0f, 0.0f)}));
    CHECK_FALSE(Round.IsFinished());

    // The hill: the character walks up the terrain
    CHECK(Test.Walk({FVector2(2080.0f, 0.0f)}));
    CHECK(FValleyTest::GetPlace(Test.Player).Z > 350.0f);
    CHECK_MESSAGE(Round.GetCollectedCount() == 4, "The coin of the hill");

    // The cellar: through the hole in the terrain, and out again
    CHECK(Test.Walk({FVector2(0.0f, 0.0f), FVector2(-300.0f, -300.0f), FVector2(-1550.0f, -300.0f),
        FVector2(-1550.0f, 370.0f), FVector2(-780.0f, 370.0f), FVector2(-500.0f, 200.0f)}));
    CHECK(FValleyTest::GetPlace(Test.Player).Z < -200.0f);
    CHECK_MESSAGE(Round.GetCollectedCount() == 5, "The coin of the cellar");
    CHECK(Test.Walk({FVector2(-780.0f, 370.0f), FVector2(-1550.0f, 370.0f), FVector2(-1800.0f, -650.0f)}));
    CHECK(Test.Walk({FVector2(-1950.0f, -700.0f)}));

    // The track: only the cart gets the blue coin, and it counts once
    MCart& Cart = *Test.World->FindEntity("Cart").FindBehavior<MCart>();
    MSeat& Seat = *Cart.GetEntity().FindBehavior<MSeat>();
    Seat.Enter(Test.Player);
    CHECK_FALSE(Test.Player.IsActive());
    CHECK(Test.DriveTo(Cart, FVector2(-1500.0f, -1900.0f), 6));
    CHECK(Test.DriveTo(Cart, FVector2(-300.0f, -2250.0f), 6));
    CHECK(Test.DriveTo(Cart, FVector2(1300.0f, -2250.0f), 6));
    CHECK_MESSAGE(Round.GetCollectedCount() == 6, "The coin of the track");
    Seat.Leave();
    for (int32 Index = 0; Index < 60; ++Index)
    {
        Test.Step();
    }
    CHECK(Test.Player.IsActive());
    CHECK(Test.Character->IsOnGround());

    // The finish
    CHECK_FALSE(Round.IsFinished());
    CHECK(Test.Walk({FVector2(1300.0f, -1700.0f), FVector2(1300.0f, -600.0f), FVector2(400.0f, 0.0f), FVector2(20.0f, 0.0f)}));
    CHECK(Round.IsFinished());
    const float Time = Round.GetTime();
    Test.Step();
    CHECK(Round.GetTime() == Time);
    MESSAGE("The round took ", Time, " seconds");
}

TEST_CASE("The cart does not roll away without a driver")
{
    FValleyTest Test;
    const MEntity Cart = Test.World->FindEntity("Cart");
    for (int32 Index = 0; Index < 120; ++Index)
    {
        Test.Step();
    }
    const FVector Rest = FValleyTest::GetPlace(Cart);
    for (int32 Index = 0; Index < 300; ++Index)
    {
        Test.Step();
    }
    CHECK((FValleyTest::GetPlace(Cart) - Rest).Length() < 5.0f);
}
