#include "Cart/MCart.h"
#include "Components/MComponentRegistry.h"
#include "Doors/MPressurePlate.h"
#include "Game/Data/FPlaygroundGameSettings.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "Rocket/MRocket.h"
#include "Round/MCoin.h"
#include "Round/MGoal.h"
#include "Round/MHint.h"
#include "Round/MRound.h"
#include "Seats/MSeat.h"

// The game's module: registers its behaviors, its settings and the round, so the editor can add, show and save them
class MPlaygroundModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        MComponentRegistry& Components = Registries.GetRegistry<MComponentRegistry>();
        Components.Register<MCart>();
        Components.Register<MCoin>();
        Components.Register<MGoal>();
        Components.Register<MHint>();
        Components.Register<MPressurePlate>();
        Components.Register<MRocket>();
        Components.Register<MSeat>();
        Components.RegisterStruct<FPlaygroundGameSettings>();
        MRound::RegisterSubsystem(Components);
    }
};

IMPLEMENT_MODULE(MPlaygroundModule)
