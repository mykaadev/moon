#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "World/Flipbooks/Components/CFlipbookComponent.h"
#include "World/Flipbooks/Libraries/LFlipbooksLibrary.h"
#include "World/Flipbooks/Subsystems/SFlipbookLibrarySubsystem.h"
#include "World/Flipbooks/Subsystems/SFlipbooksSubsystem.h"
#include "World/Flipbooks/Types/FFlipbookEvents.h"
#include "World/Objects/MWorld.h"
#include "World/Types/FWorldAssetTypes.h"

#include <doctest/doctest.h>

/** A flipbook of the pieces A, B and C at 10 frames per second, B twice as long */
static FFlipbook MakeTestFlipbook()
{
    FFlipbook Flipbook;
    Flipbook.FramesPerSecond = 10.0f;
    for (const char* const Name : {"A", "B", "C"})
    {
        Flipbook.Frames.Emplace().Piece = Name;
    }
    Flipbook.Frames[1].Length = 2;
    return Flipbook;
}

/** The pieces that show at the first Count steps, as one word */
static FString ReadSteps(const FFlipbook& Flipbook, int32 Count)
{
    FString Steps;
    for (int32 Step = 0; Step < Count; ++Step)
    {
        Steps += Flipbook.Frames[LFlipbooksLibrary::GetFrameAtStep(Flipbook, Step)].Piece;
    }
    return Steps;
}

TEST_CASE("A flipbook shows each frame for its length, then starts again or stays")
{
    FFlipbook Flipbook = MakeTestFlipbook();
    CHECK(ReadSteps(Flipbook, 6) == "ABBCAB");
    CHECK(LFlipbooksLibrary::GetFrameAt(Flipbook, 0.0f) == 0);
    CHECK(LFlipbooksLibrary::GetFrameAt(Flipbook, 0.25f) == 1);
    CHECK(LFlipbooksLibrary::GetFrameAt(Flipbook, 0.45f) == 0);
    Flipbook.bLoop = false;
    CHECK(ReadSteps(Flipbook, 6) == "ABBCCC");
    CHECK(LFlipbooksLibrary::GetFrameAt(FFlipbook(), 1.0f) == IndexNone);
}

TEST_CASE("A flipbook plays in reverse, and forward then back")
{
    FFlipbook Flipbook = MakeTestFlipbook();
    Flipbook.Play = EFlipbookPlay::Reverse;
    CHECK(ReadSteps(Flipbook, 5) == "CBBAC");
    Flipbook.Play = EFlipbookPlay::PingPong;
    CHECK(ReadSteps(Flipbook, 8) == "ABBCBBAB");
    Flipbook.Frames.SetNum(1);
    CHECK(ReadSteps(Flipbook, 3) == "AAA");
}

TEST_CASE("A frame fires its event once each time that it starts")
{
    FFlipbook Flipbook = MakeTestFlipbook();
    Flipbook.Frames[1].Event = "Footstep";
    CHECK(LFlipbooksLibrary::GetEventAtStep(Flipbook, 0).IsEmpty());
    CHECK(LFlipbooksLibrary::GetEventAtStep(Flipbook, 1) == "Footstep");
    CHECK(LFlipbooksLibrary::GetEventAtStep(Flipbook, 2).IsEmpty());
    CHECK(LFlipbooksLibrary::GetEventAtStep(Flipbook, 5) == "Footstep");
    Flipbook.bLoop = false;
    CHECK(LFlipbooksLibrary::GetEventAtStep(Flipbook, 5).IsEmpty());
}

// Counts the events of the flipbook on its entity
class BFrameEventCounterBehavior final : public BBehavior
{
public: // Functions
    /** Counts one more event */
    void OnFrameEvent(const FString&) { ++Heard; }

public: // Variables
    /** How many events it heard */
    int32 Heard = 0;
};

TEST_CASE("A flipbook whose time stands still at its start fires the event of its first frame only once it goes on")
{
    const FString Directory = LPathLibrary::Combine(LFileSystemLibrary::GetTempDirectory(), FString::Format("MoonFlipbookTest-{}", FGuid::NewGuid()));
    REQUIRE(LFileSystemLibrary::CreateDirectories(Directory).IsOk());
    FFlipbook Flipbook = MakeTestFlipbook();
    Flipbook.Frames[0].Event = "Footstep";
    FAssetMeta Meta;
    Meta.Id = FAssetId::New();
    Meta.Type = "Flipbook";
    REQUIRE(LAssetFileLibrary::Save(LPathLibrary::Combine(Directory, "Walk.asset"), Meta, LFlipbooksLibrary::Write(Flipbook)).IsOk());
    MAssetTypeRegistry AssetTypes;
    FWorldAssetTypes::Register(AssetTypes);
    const TUniquePtr<MAssetRegistry> Registry = MAssetRegistry::Create(Directory, AssetTypes).StealValue();
    MSession Session;
    Session.Seed(*Registry);
    Session.AddSubsystem<SFlipbookLibrarySubsystem>(EFramePhase::BeforeRender);
    Session.Start();
    {
        TUniquePtr<MWorld> World = MWorld::Create(nullptr, EWorldType::Game, &Session);
        World->AddSubsystem<SFlipbooksSubsystem>(ETickGroup::Late);
        const FEntity Hero = World->CreateEntity("Hero");
        CFlipbookComponent& Player = Hero.AddComponent<CFlipbookComponent>();
        Player.Flipbook = Meta.Id;
        Player.Speed = 0.0f;
        BFrameEventCounterBehavior& Counter = Hero.AddBehavior<BFrameEventCounterBehavior>();
        Hero.AddComponent<FFlipbookEvents>().OnFrameEvent.Add(&Counter, &BFrameEventCounterBehavior::OnFrameEvent);

        // The hero stands, then the game's clock does
        for (int32 Frame = 0; Frame < 10; ++Frame)
        {
            World->Update(0.01f);
        }
        CHECK(Counter.Heard == 0);
        Hero.EditComponent<CFlipbookComponent>().Speed = 1.0f;
        World->Update(0.0f);
        CHECK(Counter.Heard == 0);

        // The first frame starts once, and again after the round of 4 steps of 0.1 seconds
        World->Update(0.01f);
        CHECK(Counter.Heard == 1);
        World->Update(0.01f);
        CHECK(Counter.Heard == 1);
        World->Update(0.4f);
        CHECK(Counter.Heard == 2);
    }
    Session.Stop();
    (void)LFileSystemLibrary::DeleteDirectoryRecursively(Directory);
}

TEST_CASE("A flipbook reads back as it was written, and a bad one names its file")
{
    FFlipbook Flipbook = MakeTestFlipbook();
    Flipbook.Frames[2].Event = "Land";
    Flipbook.Play = EFlipbookPlay::PingPong;
    Flipbook.bLoop = false;
    const TResult<FFlipbook> Read = LFlipbooksLibrary::Parse(LFlipbooksLibrary::Write(Flipbook, "# A flame\n"), "Flame.flipbook");
    REQUIRE(Read.IsOk());
    CHECK(Read->FramesPerSecond == 10.0f);
    CHECK(Read->Play == EFlipbookPlay::PingPong);
    CHECK_FALSE(Read->bLoop);
    REQUIRE(Read->Frames.Num() == 3);
    CHECK(Read->Frames[1].Piece == "B");
    CHECK(Read->Frames[1].Length == 2);
    CHECK(Read->Frames[2].Event == "Land");
    CHECK(LFlipbooksLibrary::Parse("[Flipbook]\nFramesPerSecond = \"four\"\n", "Bad.flipbook").GetError().Message.Contains("Bad.flipbook"));
}
