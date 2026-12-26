#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Playground/Game/Types/FPlaygroundGameSettings.h"
#include "Playground/Round/Subsystems/SRoundSubsystem.h"
#include "World/Registries/MComponentRegistry.h"

// The game's module: registers its settings and the round; its behaviors register themselves
class MPlaygroundModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        MComponentRegistry& Components = Registries.GetRegistry<MComponentRegistry>();
        Components.RegisterStruct<FPlaygroundGameSettings>();
        SRoundSubsystem::RegisterSubsystem(Components);
    }
};

IMPLEMENT_MODULE(MPlaygroundModule)
