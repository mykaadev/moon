#include "Audio/Assets/ASoundAsset.h"
#include "Audio/Components/CSoundSurfaceComponent.h"
#include "Audio/Effects/Types/SoundEffects.h"
#include "Audio/Libraries/LAudioSpaceLibrary.h"
#include "Audio/Mixer/Objects/MSoundMixer.h"
#include "Audio/Space/Objects/MSoundSpace.h"
#include "Audio/Types/FSoundSettings.h"
#include "World/Components/CTransformComponent.h"
#include "World/Objects/MWorld.h"
#include "World/Registries/MComponentRegistry.h"
#include "World/Subsystems/SSubsystem.h"

#include <doctest/doctest.h>

// Walls without any physics: each entity in the list is a box, not turned
class STestWallsSubsystem final : public SSubsystem, public ISolids
{
public: // Types
    /** One wall */
    struct FWall final
    {
        FEntity Entity;
        FVector Min;
        FVector Max;
    };

public: // Functions
    //~ Begin SSubsystem
    const ISolids* GetSolids() const override { return this; }
    //~ End SSubsystem

    //~ Begin ISolids
    TOptional<FSolidHit> FindSolid(const FVector& From, const FVector& To) const override
    {
        TOptional<FSolidHit> First;
        const FVector Way = To - From;
        for (const FWall& Wall : Walls)
        {
            float Enter = 0.0f;
            float Leave = 1.0f;
            int32 Side = IndexNone;
            for (int32 Axis = 0; Axis < 3; ++Axis)
            {
                if (LMathLibrary::Abs(Way[Axis]) < 1.0e-6f)
                {
                    Leave = From[Axis] > Wall.Min[Axis] && From[Axis] < Wall.Max[Axis] ? Leave : -1.0f;
                    continue;
                }
                const float A = (Wall.Min[Axis] - From[Axis]) / Way[Axis];
                const float B = (Wall.Max[Axis] - From[Axis]) / Way[Axis];
                if (LMathLibrary::Min(A, B) > Enter)
                {
                    Enter = LMathLibrary::Min(A, B);
                    Side = Axis;
                }
                Leave = LMathLibrary::Min(Leave, LMathLibrary::Max(A, B));
            }
            if (Side == IndexNone || Enter > Leave || (First.IsSet() && First->Distance < Way.Length() * Enter))
            {
                continue;
            }
            FSolidHit Hit;
            Hit.Entity = Wall.Entity;
            Hit.Point = From + Way * Enter;
            Hit.Normal[Side] = Way[Side] > 0.0f ? -1.0f : 1.0f;
            Hit.Distance = Way.Length() * Enter;
            First = Hit;
        }
        return First;
    }
    TOptional<FVector> FindLastStill(const FVector&, const FVector&) const override { return {}; }
    uint64 GetStillNumber(const FVector&, const FVector&) const override { return 0; }
    bool MayHaveSolid(const FVector&, const FVector&) const override { return !Walls.IsEmpty(); }
    //~ End ISolids

public: // Variables
    /** The walls */
    TArray<FWall> Walls;
};

// A world with walls, a listener and one sound
struct FSpaceTest final
{
    explicit FSpaceTest(bool bFlat)
    {
        Types.Register<CTransformComponent>();
        Types.Register<CSoundSurfaceComponent>();
        Types.RegisterSubsystem<STestWallsSubsystem>(FSubsystemType());
        World = MWorld::Create(&Types, EWorldType::Game);
        Listener.Plane.bFlat = bFlat;
        Sound.Reach.Near = 100.0f;
        Sound.Reach.Far = 6000.0f;
    }

    /** Adds a wall from Min to Max */
    FEntity AddWall(const FVector& Min, const FVector& Max)
    {
        const FEntity Entity = World->CreateEntity("Wall");
        World->FindSubsystem<STestWallsSubsystem>()->Walls.Emplace(Entity, Min, Max);
        return Entity;
    }

    /** A room of Size around the origin, whose wall in front has a door of Door at its right side */
    void AddRoom(float Size, float Door)
    {
        static constexpr float Thick = 20.0f;
        const float Half = Size * 0.5f;
        AddWall(FVector(-Half - Thick, -Half, -Half), FVector(-Half, Half, Half));
        AddWall(FVector(Half, -Half, -Half), FVector(Half + Thick, Half - Door, Half));
        AddWall(FVector(-Half, -Half - Thick, -Half), FVector(Half, -Half, Half));
        AddWall(FVector(-Half, Half, -Half), FVector(Half, Half + Thick, Half));
        if (!Listener.Plane.bFlat)
        {
            AddWall(FVector(-Half, -Half, -Half - Thick), FVector(Half, Half, -Half));
            AddWall(FVector(-Half, -Half, Half), FVector(Half, Half, Half + Thick));
        }
    }

    /** Lets Seconds pass */
    void Pass(float Seconds)
    {
        MSoundSpace::FSound* const Sounds[] = {&Sound};
        for (float Passed = 0.0f; Passed < Seconds; Passed += 0.02f)
        {
            Space.Update(*World, Listener, FEntity(), Settings, 40, Sounds, 0.02f);
        }
    }

    MComponentRegistry Types;
    TUniquePtr<MWorld> World;
    MSoundSpace Space;
    FSoundSettings Settings;
    FSoundListener Listener;
    MSoundSpace::FSound Sound;
};

TEST_CASE("Walls muffle a sound, bounce it and ring, and it comes through an open door, in 3D and on the plane of a 2D scene")
{
    for (const bool bFlat : {false, true})
    {
        CAPTURE(bFlat);
        FSpaceTest Test(bFlat);

        // Nothing is in the way, and nothing comes back
        Test.Sound.Place = FVector(1000.0f, 0.0f, 0.0f);
        Test.Pass(0.1f);
        CHECK(Test.Sound.Path.Open == 1.0f);
        CHECK(Test.Space.GetRoom().Amount == 0.0f);

        // Behind the wall of a closed room it is soft and dull, as much as the wall says
        Test.AddRoom(800.0f, 0.0f);
        Test.Pass(1.0f);
        CHECK(Test.Sound.Path.Open < 0.3f);
        CHECK(Test.Sound.Path.Cutoff < 3000.0f);
        CHECK_FALSE(Test.Sound.Path.From.IsSet());
        Test.World->FindSubsystem<STestWallsSubsystem>()->Walls[1].Entity.AddComponent<CSoundSurfaceComponent>().LetsThrough = 0.9f;
        Test.Pass(1.0f);
        CHECK(Test.Sound.Path.Open > 0.8f);

        // In the room, its walls throw it back and it rings. A curtain on each wall takes both away
        Test.Sound.Place = FVector(200.0f, 100.0f, 0.0f);
        Test.Pass(3.0f);
        CHECK(Test.Sound.Path.Open == doctest::Approx(1.0f).epsilon(0.01));
        REQUIRE(Test.Sound.Path.Bounces.Num() == 4);
        const float Decay = Test.Space.GetRoom().Decay;
        CHECK(Decay > 0.5f);
        CHECK(Decay < 3.0f);
        CHECK(Test.Space.GetRoom().Amount > 0.2f);
        Test.Settings.WallsAbsorb = 0.8f;
        Test.World->FindSubsystem<STestWallsSubsystem>()->Walls[1].Entity.EditComponent<CSoundSurfaceComponent>().Absorbs = 0.8f;
        Test.Pass(3.0f);
        CHECK(Test.Space.GetRoom().Decay < Decay * 0.3f);
        CHECK(Test.Sound.Path.Bounces[0].Strength < 0.3f);

        // Through an open door, a sound comes from the door
        Test.World->FindSubsystem<STestWallsSubsystem>()->Walls.Clear();
        Test.AddRoom(800.0f, 150.0f);
        Test.Sound.Place = FVector(900.0f, -300.0f, 0.0f);
        Test.Pass(2.0f);
        REQUIRE(Test.Sound.Path.From.IsSet());
        CHECK(Test.Sound.Path.From->Y > 200.0f);
        CHECK(Test.Sound.Path.Open > 0.5f);
        CHECK(Test.Sound.Path.Length > 1000.0f);
    }
}

TEST_CASE("The mixer plays a sound at the ears as its way says: later, dull, from walls and with what a bus does to it")
{
    // A click, and then two seconds of silence
    static constexpr int32 Rate = 48000;
    TArray<int16> Click;
    Click.SetNum(2 * Rate, 0);
    Click[Rate / 100] = 16384;
    const auto Play = [&Click](const auto& Change)
    {
        MSoundMixer Mixer(4, static_cast<float>(Rate));
        TArray<float> Out;
        Out.SetNum(2 * Rate, 0.0f);
        FMixFrame& Frame = Mixer.GetNext();
        Frame.Buses.SetNum(1);
        FMixVoice& Voice = Frame.Voices[0];
        Voice.Serial = 1;
        Voice.Samples = Click.GetData();
        Voice.Frames = Click.Num();
        Voice.Rate = static_cast<float>(Rate);
        Voice.bPlaced = true;
        Voice.Ears[0].Left = 0.5f;
        Voice.Ears[1].Right = 0.5f;
        Change(Frame, Voice);
        Mixer.Show();
        Mixer.Mix(Out.GetData(), Rate);
        return Out;
    };
    const auto GetLoudest = [](const TArray<float>& Out, float From, float To, int32 Side)
    {
        float Loudest = 0.0f;
        for (int32 Frame = static_cast<int32>(From * Rate); Frame < static_cast<int32>(To * Rate); ++Frame)
        {
            Loudest = LMathLibrary::Max(Loudest, LMathLibrary::Abs(Out[Frame * 2 + Side]));
        }
        return Loudest;
    };

    // Straight to both ears, and nothing after it
    const TArray<float> Plain = Play([](FMixFrame&, FMixVoice&) {});
    const float Loud = GetLoudest(Plain, 0.0f, 0.05f, 0);
    CHECK(Loud > 0.15f);
    CHECK(GetLoudest(Plain, 0.0f, 0.05f, 1) == doctest::Approx(Loud));
    CHECK(GetLoudest(Plain, 0.05f, 1.0f, 0) < 0.001f);

    // A wall takes the high tones, which are most of a click
    const TArray<float> Dull = Play([](FMixFrame&, FMixVoice& Voice) { Voice.Ears[0].Cutoff = Voice.Ears[1].Cutoff = 300.0f; });
    CHECK(GetLoudest(Dull, 0.0f, 0.05f, 0) < Loud * 0.4f);

    // A bounce a tenth of a second later, only on the right
    const TArray<float> Bounced = Play([](FMixFrame&, FMixVoice& Voice)
    {
        Voice.Bounces[0].Delay = 0.1f;
        Voice.Bounces[0].Right = 0.5f;
    });
    CHECK(GetLoudest(Bounced, 0.09f, 0.12f, 1) > Loud * 0.3f);
    CHECK(GetLoudest(Bounced, 0.09f, 0.12f, 0) < 0.001f);
    CHECK(GetLoudest(Bounced, 0.02f, 0.09f, 1) < 0.001f);

    // A room rings on and dies away; an echo of a bus comes again and again
    const TArray<float> Rings = Play([](FMixFrame& Frame, FMixVoice& Voice)
    {
        Voice.Room = 1.0f;
        Frame.RoomVolume = 1.0f;
        Frame.Decay = 0.6f;
    });
    CHECK(GetLoudest(Rings, 0.1f, 0.3f, 0) > 0.001f);
    CHECK(GetLoudest(Rings, 0.8f, 1.0f, 0) < GetLoudest(Rings, 0.1f, 0.3f, 0) * 0.1f);
    FEchoEffect Echo;
    Echo.Delay = 0.2f;
    Echo.Amount = 0.8f;
    Echo.Repeats = 0.5f;
    const TArray<float> Echoes = Play([&Echo](FMixFrame& Frame, FMixVoice&)
    {
        const TSharedPtr<FMixChain> Chain = MakeShared<FMixChain>();
        Chain->Effects.Add(Echo);
        const TSharedPtr<TArray<float>> Memory = MakeShared<TArray<float>>();
        Memory->SetNum(Echo.GetMemorySize(static_cast<float>(Rate)), 0.0f);
        Chain->Memories.Add(Memory);
        Frame.Buses[0].Chain = Chain;
    });
    const float First = GetLoudest(Echoes, 0.19f, 0.25f, 0);
    CHECK(First > Loud * 0.2f);
    CHECK(GetLoudest(Echoes, 0.39f, 0.45f, 0) < First);
    CHECK(GetLoudest(Echoes, 0.39f, 0.45f, 0) > First * 0.1f);
}

TEST_CASE("The ears of a 2D scene stand before the picture: right is right, and only the plane counts for how loud it is")
{
    FSoundListener Listener;
    Listener.Plane.bFlat = true;
    Listener.Plane.Plane = EScenePlane::Side;
    Listener.Place = FVector(-5000.0f, 100.0f, 0.0f);
    const FVector Place(300.0f, 900.0f, 0.0f);
    CHECK(LAudioSpaceLibrary::GetDistance(Listener, Place) == doctest::Approx(800.0f));
    FEarHearing Left;
    FEarHearing Right;
    LAudioSpaceLibrary::GetEars(LAudioSpaceLibrary::GetWay(Listener, Place), false, Left, Right);
    CHECK(Right.Volume > Left.Volume * 1.5f);
    CHECK(Left.Volume > 0.1f);

    // In 3D it is the way that the head faces
    Listener.Plane.bFlat = false;
    Listener.Place = FVector();
    Listener.Rotation = FQuat::FromAxisAngle(FVector::Up(), LMathLibrary::Pi);
    LAudioSpaceLibrary::GetEars(LAudioSpaceLibrary::GetWay(Listener, FVector(0.0f, 1000.0f, 0.0f)), true, Left, Right);
    CHECK(Left.Volume > Right.Volume);
    CHECK(Right.Delay > Left.Delay);
    CHECK(Right.Cutoff < Left.Cutoff);
}
