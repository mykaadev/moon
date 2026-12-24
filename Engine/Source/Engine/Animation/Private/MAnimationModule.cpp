#include "AnimationSets/AnimationNotifies.h"
#include "AnimationSets/Data/FAnimationSet.h"
#include "AnimationSets/MAnimationSets.h"
#include "Animators/MAnimators.h"
#include "Assets/MAssetTypes.h"
#include "Blueprints/Data/FAnimationBlueprint.h"
#include "Blueprints/MAnimationBlueprints.h"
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
        FAssetTypeDesc Blueprint;
        Blueprint.Icon = EUIIcon::RefreshCw;
        Blueprint.Hue = EUIHue::Violet;
        Blueprint.Tone = EUITone::Accent;
        Blueprint.Order = 3;
        FGraphKinds::Register<FAnimationBlueprint>(Registries, MoveTemp(Blueprint));
        MComponentRegistry& Types = Registries.GetRegistry<MComponentRegistry>();
        MAnimationSets::RegisterSubsystem(Types);
        MAnimationBlueprints::RegisterSubsystem(Types);
        MAnimators::RegisterSubsystem(Types);
    }
};

IMPLEMENT_MODULE(MAnimationModule)
