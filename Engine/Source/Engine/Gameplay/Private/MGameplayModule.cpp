#include "Characters/MCharacter.h"
#include "Components/MComponentRegistry.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"

// Ready-made parts of games, such as a character that walks and jumps
class MGameplayModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        Registries.GetRegistry<MComponentRegistry>().Register<MCharacter>();
    }
};

IMPLEMENT_MODULE(MGameplayModule)
