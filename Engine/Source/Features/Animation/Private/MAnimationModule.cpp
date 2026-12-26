#include "Animation/AnimationGraphs/Subsystems/SAnimationGraphsSubsystem.h"
#include "Animation/AnimationGraphs/Types/FAnimationGraph.h"
#include "Animation/AnimationSets/Subsystems/SAnimationSetsSubsystem.h"
#include "Animation/AnimationSets/Types/AnimationNotifies.h"
#include "Animation/AnimationSets/Types/FAnimationSet.h"
#include "Animation/Animators/Subsystems/SAnimatorsSubsystem.h"
#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "World/DataFiles/Libraries/LDataAssetTypesLibrary.h"
#include "World/Graphs/Libraries/LGraphKindsLibrary.h"
#include "World/Registries/MComponentRegistry.h"

// Animation sets and the Animators that play them
class MAnimationModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        FAssetTypeDesc Set;
        Set.Icon = EUIIcon::Film;
        Set.Hue = EUIHue::Orange;
        Set.Tone = EUITone::Accent;
        Set.Order = 3;
        LDataAssetTypesLibrary::Register<FAnimationSet>(Registries.GetRegistry<MAssetTypeRegistry>(), MoveTemp(Set));
        FAssetTypeDesc Graph;
        Graph.Icon = EUIIcon::RefreshCw;
        Graph.Hue = EUIHue::Violet;
        Graph.Tone = EUITone::Accent;
        Graph.Order = 3;
        LGraphKindsLibrary::Register<FAnimationGraph>(Registries, MoveTemp(Graph));
        MComponentRegistry& Types = Registries.GetRegistry<MComponentRegistry>();
        SAnimationSetsSubsystem::RegisterSubsystem(Types);
        SAnimationGraphsSubsystem::RegisterSubsystem(Types);
        SAnimatorsSubsystem::RegisterSubsystem(Types);
    }
};

IMPLEMENT_MODULE(MAnimationModule)
