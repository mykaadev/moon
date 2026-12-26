#pragma once

#include "Animation/AnimationGraphs/Subsystems/SAnimationGraphsSubsystem.h"
#include "Animation/AnimationGraphs/Types/PoseNodes.h"
#include "Animation/AnimationSets/Subsystems/SAnimationSetsSubsystem.h"
#include "Animation/AnimationSets/Types/AnimationNotifies.h"
#include "Animation/AnimationSets/Types/FAnimationSet.h"
#include "Animation/Animators/Components/CAnimatorComponent.h"
#include "Animation/Animators/Libraries/LAnimatorsLibrary.h"
#include "Animation/Animators/Subsystems/SAnimatorsSubsystem.h"
#include "Animation/Animators/Types/FAnimatorEvents.h"
#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Objects/MAssetLoader.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Modules/Registries/MKindRegistry.h"
#include "World/Components/CSpriteComponent.h"
#include "World/Components/CTransformComponent.h"
#include "MAnimationGraphMaker.h"
#include "World/DataFiles/Libraries/LDataAssetTypesLibrary.h"
#include "World/DataFiles/Libraries/LDataFilesLibrary.h"
#include "World/DataFiles/Subsystems/SDataLibrarySubsystem.h"
#include "World/Flipbooks/Libraries/LFlipbooksLibrary.h"
#include "World/Flipbooks/Subsystems/SFlipbookLibrarySubsystem.h"
#include "World/Objects/MWorld.h"
#include "World/Registries/MComponentRegistry.h"
#include "World/Types/FWorldAssetTypes.h"

#include <doctest/doctest.h>

// A behavior that writes down what an Animator tells
class BAnimationListenerBehavior final : public BBehavior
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
        : Directory(LPathLibrary::Combine(LFileSystemLibrary::GetTempDirectory(), FString::Format("Animation-{}", FGuid::NewGuid().ToString())))
    {
        REQUIRE(LFileSystemLibrary::CreateDirectories(Directory));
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
        LDataAssetTypesLibrary::Register<FAnimationSet>(AssetTypes);
        LDataAssetTypesLibrary::Register<FAnimationGraph>(AssetTypes);
    }

    ~MAnimationTest()
    {
        World.Reset();
        Session.Stop();
        (void)LFileSystemLibrary::DeleteDirectoryRecursively(Directory);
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
        return Save(Name, "Flipbook", LFlipbooksLibrary::Write(Flipbook));
    }

    /** Writes Set as a file */
    FAssetId AddSet(FStringView Name, const FAnimationSet& Set, FAssetId Id = FAssetId::New())
    {
        return Save(Name, "AnimationSet", LDataFilesLibrary::Write(LReflectionLibrary::GetStruct<FAnimationSet>(), &Set), Id);
    }

    /** Writes Graph as a file */
    FAssetId AddGraph(FStringView Name, const FAnimationGraph& Graph, FAssetId Id = FAssetId::New())
    {
        return Save(Name, "AnimationGraph", LDataFilesLibrary::Write(LReflectionLibrary::GetStruct<FAnimationGraph>(), &Graph), Id);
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
    FEntity Begin(const MAnimationGraphMaker& Maker)
    {
        FAnimationGraph Graph = Maker.Graph;
        Graph.Set = AddMovesSet();
        const FAssetId Id = AddGraph("Graph", Graph);
        const FEntity Hero = Begin(FAssetId());
        Hero.EditComponent<CAnimatorComponent>().Graph = Id;
        return Hero;
    }

    /** Opens the files, and makes a world with an entity that plays Set */
    FEntity Begin(FAssetId Set)
    {
        Registry = MAssetRegistry::Create(Directory, AssetTypes).StealValue();
        Session.Seed(*Registry);
        Loader = MakeUnique<MAssetLoader>(*Registry, nullptr);
        Session.Seed(*Loader);
        Session.AddSubsystem<SDataLibrarySubsystem>(EFramePhase::BeforeRender);
        Session.AddSubsystem<SFlipbookLibrarySubsystem>(EFramePhase::BeforeRender);
        Session.AddSubsystem<SAnimationSetsSubsystem>(EFramePhase::BeforeRender);
        Session.AddSubsystem<SAnimationGraphsSubsystem>(EFramePhase::BeforeRender);
        Session.Start();
        World = MWorld::Create(nullptr, EWorldType::Game, &Session);
        World->AddSubsystem<SAnimatorsSubsystem>(ETickGroup::Late);
        return AddHero(Set);
    }

    /** One more entity that plays Set */
    FEntity AddHero(FAssetId Set) const
    {
        const FEntity Hero = World->CreateEntity("Hero");
        Hero.FindOrAddComponent<CTransformComponent>();
        Hero.AddComponent<CSpriteComponent>();
        Hero.AddComponent<CAnimatorComponent>().Set = Set;
        return Hero;
    }

    /** A behavior on Entity that writes down what its Animator tells */
    static BAnimationListenerBehavior& Listen(FEntity Entity)
    {
        BAnimationListenerBehavior& Listener = Entity.AddBehavior<BAnimationListenerBehavior>();
        FAnimatorEvents& Events = Entity.FindOrAddComponent<FAnimatorEvents>();
        Events.OnNotify.Add(&Listener, &BAnimationListenerBehavior::OnNotify);
        Events.OnNotifyEnd.Add(&Listener, &BAnimationListenerBehavior::OnNotifyEnd);
        Events.OnStarted.Add(&Listener, &BAnimationListenerBehavior::OnStarted);
        Events.OnLooped.Add(&Listener, &BAnimationListenerBehavior::OnLooped);
        Events.OnCompleted.Add(&Listener, &BAnimationListenerBehavior::OnCompleted);
        Events.OnStateEntered.Add(&Listener, &BAnimationListenerBehavior::OnStateEntered);
        Events.OnStateLeft.Add(&Listener, &BAnimationListenerBehavior::OnStateLeft);
        Events.OnOverEnded.Add(&Listener, &BAnimationListenerBehavior::OnOverEnded);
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
    static FString GetPiece(FEntity Entity) { return Entity.GetComponent<CSpriteComponent>().Piece; }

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
        REQUIRE(LAssetFileLibrary::Save(LPathLibrary::Combine(Directory, FString::Format("{}.asset", Name)), Meta, Text).IsOk());
        return Meta.Id;
    }

private: // Variables
    /** The folder of the files */
    FString Directory;

    MAssetTypeRegistry AssetTypes;

    /** The types of notifies that the files hold */
    MKindRegistry Kinds;

    TUniquePtr<MAssetRegistry> Registry;

    /** Holds the models that tests make in code */
    TUniquePtr<MAssetLoader> Loader;

    MSession Session;
};
