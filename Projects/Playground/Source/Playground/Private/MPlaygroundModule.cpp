#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Playground/Game/Types/FPlaygroundGameSettings.h"
#include "World/Registries/MComponentRegistry.h"

// The game's module: registers its settings; its behaviors and the round register themselves
class MPlaygroundModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        Registries.GetRegistry<MComponentRegistry>().RegisterStruct<FPlaygroundGameSettings>();
    }
};

IMPLEMENT_MODULE(MPlaygroundModule)
