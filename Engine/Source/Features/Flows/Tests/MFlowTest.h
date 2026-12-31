#pragma once

#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Conditions/Types/Conditions.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Core/Modules/Registries/MKindRegistry.h"
#include "Flows/Libraries/LFlowsLibrary.h"
#include "Flows/Subsystems/SFlowsSubsystem.h"
#include "Flows/Types/FlowSteps.h"
#include "World/Actions/Types/Actions.h"
#include "World/Components/CTransformComponent.h"
#include "World/DataFiles/Libraries/LDataFilesLibrary.h"
#include "World/DataFiles/Subsystems/SDataLibrarySubsystem.h"
#include "World/Graphs/Registries/MGraphKindRegistry.h"
#include "World/Objects/MWorld.h"
#include "World/Registries/MComponentRegistry.h"

#include <doctest/doctest.h>

// A step that a project adds: it waits for one of two answers
struct MSTRUCT(DisplayName("Ask")) FAskStep final : public FFlowStep
{
    void Describe(FGraphNodeDesc& Out) const override
    {
        Out.AddExecute();
        Out.AddExit("Agree");
        Out.AddExit("Refuse");
    }

    void Update(MFlowRun& Flow) const override { Flow.SetOutput("Asked", Flow.GetTime()); }

    [[nodiscard]] FStringView GetSkipExit() const override { return FStringView(); }

    void AddAnswers([[maybe_unused]] MFlowRun& Flow, TArray<FFlowAnswer>& Out) const override
    {
        Out.Emplace().Exit = "Agree";
        Out.Emplace().Exit = "Refuse";
    }
};

// A type of flow that a project makes
struct MSTRUCT(DisplayName("Talk")) FTalk final : public FFlow
{
    MPROPERTY(EditAnywhere)
    FString Speaker;
};

// Writes down where flows go
class BFlowListenerBehavior final : public BBehavior
{
public: // Functions
    void OnStep(const FFlowEvent& Event) { Heard += FString::Format("{} ", Event.Node); }
    void OnEnded(const FFlowEvent& Event) { Heard += FString::Format("end:{} ", Event.Exit); }
    void OnSignal(const FString& Signal) { Heard += FString::Format("!{} ", Signal); }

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

// A flow in a few words. The id of a node is its name
template <typename FlowType>
class TFlowMaker final
{
public: // Functions
    TFlowMaker() { Add<FFlowStartStep>("start"); }

    /** Adds a node after the node After, linked from its pin Pin */
    template <typename StepType>
    StepType& Add(FStringView Id, FStringView After = "", FStringView Pin = "Exit")
    {
        FFlowNode& Node = Flow.Nodes.Emplace();
        Node.Id = FString(Id);
        StepType& Step = Node.Value.template Set<StepType>();
        if (!After.IsEmpty())
        {
            Link(After, Pin, Id);
        }
        return Step;
    }

    /** Links two nodes */
    void Link(FStringView From, FStringView Out, FStringView To, FStringView In = "Execute")
    {
        FGraphLink& Added = Flow.Links.Emplace();
        Added.Id = FString::Format("Link{}", Flow.Links.Num());
        Added.From = FString(From);
        Added.Out = FString(Out);
        Added.To = FString(To);
        Added.In = FString(In);
    }

    /** Adds a value */
    void Value(FStringView Name, EValueKind Kind, FStringView Start)
    {
        FFlowValue& Added = Flow.Values.Emplace();
        Added.Name = FString(Name);
        Added.Kind = Kind;
        Added.Start = FString(Start);
    }

public: // Variables
    /** The flow */
    FlowType Flow;
};

using MFlowMaker = TFlowMaker<FFlow>;

// A project with flows in a folder of its own, and a world that runs them
class MFlowTest final
{
public: // Functions
    MFlowTest()
        : Directory(LPathLibrary::Combine(LFileSystemLibrary::GetTempDirectory(), FString::Format("Flows-{}", FGuid::NewGuid().ToString())))
    {
        REQUIRE(LFileSystemLibrary::CreateDirectories(Directory));
        Registries.AddRegistry<MAssetTypeRegistry>();
        Registries.AddRegistry<MGraphKindRegistry>();
        MKindRegistry& Kinds = Registries.GetRegistry<MKindRegistry>();
        Kinds.Register<FFlowStep, FFlowStartStep>("FlowStart");
        Kinds.Register<FFlowStep, FFlowEndStep>("FlowEnd");
        Kinds.Register<FFlowStep, FFlowDelayStep>("FlowDelay");
        Kinds.Register<FFlowStep, FFlowWaitUntilStep>("FlowWaitUntil");
        Kinds.Register<FFlowStep, FFlowBranchStep>("FlowBranch");
        Kinds.Register<FFlowStep, FFlowCompareStep>("FlowCompare");
        Kinds.Register<FFlowStep, FFlowRandomStep>("FlowRandom");
        Kinds.Register<FFlowStep, FFlowSideBySideStep>("FlowSideBySide");
        Kinds.Register<FFlowStep, FFlowWaitForAllStep>("FlowWaitForAll");
        Kinds.Register<FFlowStep, FFlowRepeatStep>("FlowRepeat");
        Kinds.Register<FFlowStep, FFlowRunFlowStep>("FlowRunFlow");
        Kinds.Register<FFlowStep, FFlowSetValueStep>("FlowSetValue");
        Kinds.Register<FFlowStep, FFlowGetValueStep>("FlowGetValue");
        Kinds.Register<FFlowStep, FFlowSetPropertyStep>("FlowSetProperty");
        Kinds.Register<FFlowStep, FFlowGetPropertyStep>("FlowGetProperty");
        Kinds.Register<FFlowStep, FFlowMoveStep>("FlowMove");
        Kinds.Register<FFlowStep, FFlowSendStep>("FlowSend");
        Kinds.Register<FFlowStep, FFlowWaitForSignalStep>("FlowWaitForSignal");
        Kinds.Register<FFlowStep, FFlowDoStep>("FlowDo");
        Kinds.Register<FFlowStep, FFlowLogStep>("FlowLog");
        Kinds.Register<FFlowStep, FAskStep>("Ask");
        Kinds.Register<FAction, FSwitchAction>("Switch");
        Kinds.Register<FCondition, FValueCondition>("Value");
        LFlowsLibrary::Register<FFlow>(Registries);
        LFlowsLibrary::Register<FTalk>(Registries);
    }

    ~MFlowTest()
    {
        World.Reset();
        Session.Stop();
        (void)LFileSystemLibrary::DeleteDirectoryRecursively(Directory);
    }

    /** Writes a flow as a file, with the id Id */
    template <typename FlowType>
    FAssetId Add(const TFlowMaker<FlowType>& Maker, FAssetId Id = FAssetId::New())
    {
        FAssetMeta Meta;
        Meta.Id = Id;
        Meta.Type = MComponentRegistry::GetKey(LReflectionLibrary::GetStruct<FlowType>());
        const FString Text = LDataFilesLibrary::Write(LReflectionLibrary::GetStruct<FlowType>(), &Maker.Flow);
        REQUIRE(LAssetFileLibrary::Save(LPathLibrary::Combine(Directory, FString::Format("{}.asset", Meta.Id.ToString())), Meta, Text).IsOk());
        return Meta.Id;
    }

    /** Opens the files the first time, and makes a new world with an entity called Hero */
    void Begin()
    {
        if (!Assets.IsValid())
        {
            Assets = MAssetRegistry::Create(Directory, Registries.GetRegistry<MAssetTypeRegistry>()).StealValue();
            Session.Seed(*Assets);
            Session.AddSubsystem<SDataLibrarySubsystem>(EFramePhase::BeforeRender);
            Session.Start();
        }
        World = MWorld::Create(&Types, EWorldType::Game, &Session);
        World->AddSubsystem<SFlowsSubsystem>(ETickGroup::PrePhysics);
        Hero = World->CreateEntity("Hero");
        Hero.FindOrAddComponent<CTransformComponent>();
        Listener = &Hero.AddBehavior<BFlowListenerBehavior>();
        SFlowsSubsystem& Flows = GetFlows();
        Flows.OnStep.Add(Listener, &BFlowListenerBehavior::OnStep);
        Flows.OnEnded.Add(Listener, &BFlowListenerBehavior::OnEnded);
        Flows.OnSignal.Add(Listener, &BFlowListenerBehavior::OnSignal);
    }

    /** Starts Flow about Hero, and gives its number */
    int32 Play(FAssetId Flow, FStringView Name = "")
    {
        FFlowPlay Settings;
        Settings.Flow = Flow;
        Settings.Entity = Hero;
        Settings.Name = FString(Name);
        const TResult<int32> Id = GetFlows().Play(MoveTemp(Settings));
        REQUIRE(Id.IsOk());
        return *Id;
    }

    /** Writes Maker as a file, begins and starts it */
    template <typename FlowType>
    int32 Run(const TFlowMaker<FlowType>& Maker)
    {
        const FAssetId Flow = Add(Maker);
        Begin();
        return Play(Flow);
    }

    /** Takes Count steps of Seconds each */
    void Step(float Seconds = 0.1f, int32 Count = 1) const
    {
        for (int32 Index = 0; Index < Count; ++Index)
        {
            World->FixedUpdate(Seconds);
        }
    }

    [[nodiscard]] SFlowsSubsystem& GetFlows() const { return *World->FindSubsystem<SFlowsSubsystem>(); }

public: // Variables
    /** The world, its entity, and who listens there, once it began */
    TUniquePtr<MWorld> World;
    FEntity Hero;
    BFlowListenerBehavior* Listener = nullptr;

private: // Variables
    /** The folder of the files */
    FString Directory;

    /** The types of assets, graphs and steps, and of components */
    MRegistries Registries;
    MComponentRegistry Types;

    TUniquePtr<MAssetRegistry> Assets;

    MSession Session;
};
