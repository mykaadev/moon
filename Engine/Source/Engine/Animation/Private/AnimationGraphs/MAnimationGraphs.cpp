#include "AnimationGraphs/MAnimationGraphs.h"

#include "AnimationGraphs/Library/FAnimationPrograms.h"
#include "Assets/MAssetRegistry.h"
#include "Components/MComponentRegistry.h"
#include "DataFiles/MDataLibrary.h"
#include "World/MSession.h"

void MAnimationGraphs::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Scope = ESubsystemScope::Session;
    Type.Phase = EFramePhase::BeforeRender;
    Types.RegisterSubsystem<MAnimationGraphs>(MoveTemp(Type));
}

void MAnimationGraphs::Initialize(MSession& Session)
{
    Assets = &Session.GetSubsystem<MAssetRegistry>();
    Files = &Session.GetSubsystem<MDataLibrary>();
}

void MAnimationGraphs::OnFrame([[maybe_unused]] float DeltaTime)
{
    for (const FAssetId Changed : Assets->GetChangedAssets())
    {
        Programs.Remove(Changed);
    }
}

TSharedPtr<const FAnimationProgram> MAnimationGraphs::Find(FAssetId Id, const MComponentRegistry* Types)
{
    if (!Id.IsValid())
    {
        return nullptr;
    }
    if (const FMade* const Found = Programs.Find(Id); Found != nullptr && (Found->bTypes || Types == nullptr))
    {
        return Found->Program;
    }
    const FAnimationGraph* const Graph = Files->Find<FAnimationGraph>(Id);
    FMade Made;
    Made.Program = Graph != nullptr ? TSharedPtr<const FAnimationProgram>(FAnimationPrograms::Make(*Graph, Types)) : nullptr;
    Made.bTypes = Types != nullptr;
    return Programs.Add(Id, MoveTemp(Made)).Program;
}
