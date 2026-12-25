#pragma once

#include "AnimationGraphs/MAnimationGraphs.h"
#include "AnimationGraphs/PoseNodes.h"
#include "AnimationSets/AnimationNotifies.h"
#include "AnimationSets/Data/FAnimationSet.h"
#include "AnimationSets/MAnimationSets.h"
#include "Animators/Components/AnimatorComponents.h"
#include "Animators/Library/FAnimators.h"
#include "Animators/MAnimators.h"
#include "Assets/Library/FAssetFile.h"
#include "Assets/MAssetLoader.h"
#include "Assets/MAssetRegistry.h"
#include "Assets/MAssetTypes.h"
#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "DataFiles/Library/FDataAssetTypes.h"
#include "DataFiles/Library/FDataFiles.h"
#include "DataFiles/MDataLibrary.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Flipbooks/Library/FFlipbooks.h"
#include "Flipbooks/MFlipbookLibrary.h"
#include "MAnimationGraphMaker.h"
#include "Modules/MKindRegistry.h"
#include "World/FWorldAssetTypes.h"
#include "World/MWorld.h"

#include <doctest/doctest.h>

// A behavior that writes down what an Animator tells
class MAnimationListener final : public MBehavior
{
public: // Functions
    void OnNotify(const FString& Name) { Heard += FString::Format("{} ", Name); }
    void OnNotifyEnd(const FString& Name) { Heard += FString::Format("-{} ", Name); }
    void OnStarted(const FString& Name) { Heard += FString::Format("start:{} ", Name); }
    void OnLooped(const FString& Name) { Heard += FString::Format("loop:{} ", Name); }
    void OnCompleted(const FString& Name) { Heard += FString::Format("done:{} ", Name); }
    void OnStateEntered(const FString& Name) { Heard += FString::Format("in:{} ", Name); }
    void OnStateLeft(const FString& Name) { Heard += FString::Format("out:{} ", Name); }
    void OnOverEnded(const FString& Name, bool bToTheEnd) { Heard += FString::Format("{}:{} ", bToTheEnd ? "over" : "cancelled", Name); }

    /** What it heard since the last time */
    [[nodiscard]] FString Take()
    {
        FString Taken = Heard;
        Heard = FString();
        return Taken;
    }

private: // Variables
    /** What it heard, each with a space after it */
    FString Heard;
};

// A project with animation files in a folder of its own, and a world that plays them
class MAnimationTest final
{
public: // Functions
    MAnimationTest()
        : Directory(FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("Animation-{}", FGuid::NewGuid().ToString())))
    {
        REQUIRE(FFileSystem::CreateDirectories(Directory));
        FWorldAssetTypes::Register(AssetTypes);
        Kinds.Register<FAnimationNotify, FNameNotify>("Name");
        Kinds.Register<FAnimationNotify, FBoxNotify>("Box");
        Kinds.Register<FAnimationNode, FResultNode>("Result");
        Kinds.Register<FAnimationNode, FPlayNode>("Play");
        Kinds.Register<FAnimationNode, FSetDirectionNode>("SetDirection");
        Kinds.Register<FAnimationNode, FRandomNode>("Random");
        Kinds.Register<FAnimationNode, FSelectNode>("Select");
        Kinds.Register<FAnimationNode, FSlotNode>("Slot");
        Kinds.Register<FAnimationNode, FLayersNode>("Layers");
        Kinds.Register<FAnimationNode, FUseResultNode>("UseResult");
        Kinds.Register<FAnimationNode, FStateMachineNode>("StateMachine");
        Kinds.Register<FAnimationNode, FEntryNode>("Entry");
        Kinds.Register<FAnimationNode, FAnyStateNode>("AnyState");
        Kinds.Register<FAnimationNode, FStateNode>("State");
        Kinds.Register<FAnimationNode, FConduitNode>("Conduit");
        Kinds.Register<FAnimationNode, FBlendNode>("Blend");
        Kinds.Register<FAnimationNode, FBlendSpaceNode>("BlendSpace");
        Kinds.Register<FAnimationNode, FLayerFromBoneNode>("LayerFromBone");
        Kinds.Register<FAnimationNode, FAdditiveNode>("Additive");
        Kinds.Register<FAnimationNode, FTwoBoneNode>("TwoBone");
        Kinds.Register<FCondition, FValueCondition>("Value");
        FDataAssetTypes::Register<FAnimationSet>(AssetTypes);
        FDataAssetTypes::Register<FAnimationGraph>(AssetTypes);
    }

    ~MAnimationTest()
    {
        World.Reset();
        Session.Stop();
        (void)FFileSystem::DeleteDirectoryRecursively(Directory);
    }

    /** Writes a flipbook of Count frames named after Name, such as Walk0, at 10 frames per second */
    FAssetId AddFlipbook(FStringView Name, int32 Count, FStringView LastEvent = {})
    {
        FFlipbook Flipbook;
        Flipbook.Texture = FAssetId::New();
        Flipbook.FramesPerSecond = 10.0f;
        for (int32 Index = 0; Index < Count; ++Index)
        {
            Flipbook.Frames.Emplace().Piece = FString::Format("{}{}", Name, Index);
        }
        Flipbook.Frames.Last().Event = FString(LastEvent);
        return Save(Name, "Flipbook", FFlipbooks::Write(Flipbook));
    }

    /** Writes Set as a file */
    FAssetId AddSet(FStringView Name, const FAnimationSet& Set, FAssetId Id = FAssetId::New())
    {
        return Save(Name, "AnimationSet", FDataFiles::Write(FReflection::GetStruct<FAnimationSet>(), &Set), Id);
    }

    /** Writes Graph as a file */
    FAssetId AddGraph(FStringView Name, const FAnimationGraph& Graph, FAssetId Id = FAssetId::New())
    {
        return Save(Name, "AnimationGraph", FDataFiles::Write(FReflection::GetStruct<FAnimationGraph>(), &Graph), Id);
    }

    /** A set with sequences whose frames take 0.1 s each: Idle (2) and Walk (4), which loop, and Attack (2), Hurt (2) and Land (1) */
    FAssetId AddMovesSet()
    {
        FAnimationSet Set;
        Set.Sequences.Add(MakeSequence("Idle", AddFlipbook("Idle", 2)));
        Set.Sequences.Add(MakeSequence("Walk", AddFlipbook("Walk", 4)));
        Set.Sequences.Add(MakeSequence("Attack", AddFlipbook("Attack", 2), false));
        Set.Sequences.Add(MakeSequence("Hurt", AddFlipbook("Hurt", 2), false));
        Set.Sequences.Add(MakeSequence("Land", AddFlipbook("Land", 1), false));
        return AddSet("Moves", Set);
    }

    /** Opens the files, and makes a world with an entity that runs Graph, with what the maker wrote */
    MEntity Begin(const MAnimationGraphMaker& Maker)
    {
        FAnimationGraph Graph = Maker.Graph;
        Graph.Set = AddMovesSet();
        const FAssetId Id = AddGraph("Graph", Graph);
        const MEntity Hero = Begin(FAssetId());
        Hero.EditComponent<FAnimatorComponent>().Graph = Id;
        return Hero;
    }

    /** Opens the files, and makes a world with an entity that plays Set */
    MEntity Begin(FAssetId Set)
    {
        Registry = MAssetRegistry::Create(Directory, AssetTypes).StealValue();
        Session.Seed(*Registry);
        Loader = MakeUnique<MAssetLoader>(*Registry, nullptr);
        Session.Seed(*Loader);
        Session.AddSubsystem<MDataLibrary>(EFramePhase::BeforeRender);
        Session.AddSubsystem<MFlipbookLibrary>(EFramePhase::BeforeRender);
        Session.AddSubsystem<MAnimationSets>(EFramePhase::BeforeRender);
        Session.AddSubsystem<MAnimationGraphs>(EFramePhase::BeforeRender);
        Session.Start();
        World = MWorld::Create(nullptr, EWorldType::Game, &Session);
        World->AddSubsystem<MAnimators>(ETickGroup::Late);
        return AddHero(Set);
    }

    /** One more entity that plays Set */
    MEntity AddHero(FAssetId Set) const
    {
        const MEntity Hero = World->CreateEntity("Hero");
        Hero.FindOrAddComponent<FTransformComponent>();
        Hero.AddComponent<FSpriteComponent>();
        Hero.AddComponent<FAnimatorComponent>().Set = Set;
        return Hero;
    }

    /** A behavior on Entity that writes down what its Animator tells */
    static MAnimationListener& Listen(MEntity Entity)
    {
        MAnimationListener& Listener = Entity.AddBehavior<MAnimationListener>();
        FAnimatorEvents& Events = Entity.FindOrAddComponent<FAnimatorEvents>();
        Events.OnNotify.Add(&Listener, &MAnimationListener::OnNotify);
        Events.OnNotifyEnd.Add(&Listener, &MAnimationListener::OnNotifyEnd);
        Events.OnStarted.Add(&Listener, &MAnimationListener::OnStarted);
        Events.OnLooped.Add(&Listener, &MAnimationListener::OnLooped);
        Events.OnCompleted.Add(&Listener, &MAnimationListener::OnCompleted);
        Events.OnStateEntered.Add(&Listener, &MAnimationListener::OnStateEntered);
        Events.OnStateLeft.Add(&Listener, &MAnimationListener::OnStateLeft);
        Events.OnOverEnded.Add(&Listener, &MAnimationListener::OnOverEnded);
        return Listener;
    }

    /** A sequence that shows Flipbook, seen from one side */
    static FAnimationSequence MakeSequence(FStringView Name, FAssetId Flipbook, bool bLoop = true)
    {
        FAnimationSequence Sequence;
        Sequence.Name = FString(Name);
        Sequence.bLoop = bLoop;
        Sequence.Pictures.Emplace().Flipbook = Flipbook;
        return Sequence;
    }

    /** The piece that Entity shows */
    static FString GetPiece(MEntity Entity) { return Entity.GetComponent<FSpriteComponent>().Piece; }

    /** Where tests put the models that they make in code, once the world began */
    MAssetLoader& GetLoader() { return *Loader; }

    /** What has the files, once the world began */
    MSession& GetSession() { return Session; }

public: // Variables
    /** The world, once it began */
    TUniquePtr<MWorld> World;

private: // Functions
    /** Writes a file of Type */
    FAssetId Save(FStringView Name, FStringView Type, FStringView Text, FAssetId Id = FAssetId::New())
    {
        FAssetMeta Meta;
        Meta.Id = Id;
        Meta.Type = FString(Type);
        REQUIRE(FAssetFile::Save(FPath::Combine(Directory, FString::Format("{}.asset", Name)), Meta, Text).IsOk());
        return Meta.Id;
    }

private: // Variables
    /** The folder of the files */
    FString Directory;

    MAssetTypes AssetTypes;

    /** The types of notifies that the files hold */
    MKindRegistry Kinds;

    TUniquePtr<MAssetRegistry> Registry;

    /** Holds the models that tests make in code */
    TUniquePtr<MAssetLoader> Loader;

    MSession Session;
};
