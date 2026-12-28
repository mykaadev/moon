#include "Animation/AnimationGraphs/Subsystems/SAnimationGraphsSubsystem.h"

#include "Animation/AnimationGraphs/Libraries/LAnimationProgramsLibrary.h"
#include "World/DataFiles/Subsystems/SDataLibrarySubsystem.h"
#include "World/Objects/MSession.h"
#include "World/Registries/MComponentRegistry.h"

void SAnimationGraphsSubsystem::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Scope = ESubsystemScope::Session;
    Types.RegisterSubsystem<SAnimationGraphsSubsystem>(MoveTemp(Type));
}

void SAnimationGraphsSubsystem::Initialize(MSession& Session)
{
    Assets = &Session.GetSubsystem<MAssetRegistry>();
    Files = &Session.GetSubsystem<SDataLibrarySubsystem>();
}

TSharedPtr<const FAnimationProgram> SAnimationGraphsSubsystem::Find(FAssetId Id, const MComponentRegistry* Types)
{
    if (!Id.IsValid())
    {
        return nullptr;
    }
    if (const FMade* const Found = Programs.Find(*Assets, Id); Found != nullptr && (Found->bTypes || Types == nullptr))
    {
        return Found->Program;
    }
    const FAnimationGraph* const Graph = Files->Find<FAnimationGraph>(Id);
    FMade Made;
    Made.Program = Graph != nullptr ? TSharedPtr<const FAnimationProgram>(LAnimationProgramsLibrary::Make(*Graph, Types)) : nullptr;
    Made.bTypes = Types != nullptr;
    return Programs.Add(Id, MoveTemp(Made)).Program;
}
