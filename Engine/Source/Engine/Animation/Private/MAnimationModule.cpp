#include "AnimationGraphs/Data/FAnimationGraph.h"
#include "AnimationGraphs/MAnimationGraphs.h"
#include "AnimationSets/AnimationNotifies.h"
#include "AnimationSets/Data/FAnimationSet.h"
#include "AnimationSets/MAnimationSets.h"
#include "Animators/MAnimators.h"
#include "Assets/MAssetTypes.h"
#include "Components/MComponentRegistry.h"
#include "DataFiles/Library/FDataAssetTypes.h"
#include "Graphs/Library/FGraphKinds.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"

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
        FDataAssetTypes::Register<FAnimationSet>(Registries.GetRegistry<MAssetTypes>(), MoveTemp(Set));
        FAssetTypeDesc Graph;
        Graph.Icon = EUIIcon::RefreshCw;
        Graph.Hue = EUIHue::Violet;
        Graph.Tone = EUITone::Accent;
        Graph.Order = 3;
        FGraphKinds::Register<FAnimationGraph>(Registries, MoveTemp(Graph));
        MComponentRegistry& Types = Registries.GetRegistry<MComponentRegistry>();
        MAnimationSets::RegisterSubsystem(Types);
        MAnimationGraphs::RegisterSubsystem(Types);
        MAnimators::RegisterSubsystem(Types);
    }
};

IMPLEMENT_MODULE(MAnimationModule)
