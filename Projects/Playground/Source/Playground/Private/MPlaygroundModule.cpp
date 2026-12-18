#include "Components/MComponentRegistry.h"
#include "Game/Data/FPlaygroundGameSettings.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "Round/MRound.h"

// The game's module: registers its settings and the round; its behaviors register themselves
class MPlaygroundModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        MComponentRegistry& Components = Registries.GetRegistry<MComponentRegistry>();
        Components.RegisterStruct<FPlaygroundGameSettings>();
        MRound::RegisterSubsystem(Components);
    }
};

IMPLEMENT_MODULE(MPlaygroundModule)
