#include "Blueprints/MAnimationBlueprints.h"

#include "Assets/MAssetRegistry.h"
#include "Blueprints/Library/FAnimationPrograms.h"
#include "Components/MComponentRegistry.h"
#include "DataFiles/MDataLibrary.h"
#include "World/MSession.h"

void MAnimationBlueprints::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Scope = ESubsystemScope::Session;
    Type.Phase = EFramePhase::BeforeRender;
    Types.RegisterSubsystem<MAnimationBlueprints>(MoveTemp(Type));
}

void MAnimationBlueprints::Initialize(MSession& Session)
{
    Assets = &Session.GetSubsystem<MAssetRegistry>();
    Files = &Session.GetSubsystem<MDataLibrary>();
}

void MAnimationBlueprints::OnFrame([[maybe_unused]] float DeltaTime)
{
    for (const FAssetId Changed : Assets->GetChangedAssets())
    {
        Programs.Remove(Changed);
    }
}

TSharedPtr<const FAnimationProgram> MAnimationBlueprints::Find(FAssetId Id, const MComponentRegistry* Types)
{
    if (!Id.IsValid())
    {
        return nullptr;
    }
    if (const FMade* const Found = Programs.Find(Id); Found != nullptr && (Found->bTypes || Types == nullptr))
    {
        return Found->Program;
    }
    const FAnimationBlueprint* const Blueprint = Files->Find<FAnimationBlueprint>(Id);
    FMade Made;
    Made.Program = Blueprint != nullptr ? TSharedPtr<const FAnimationProgram>(FAnimationPrograms::Make(*Blueprint, Types)) : nullptr;
    Made.bTypes = Types != nullptr;
    return Programs.Add(Id, MoveTemp(Made)).Program;
}
