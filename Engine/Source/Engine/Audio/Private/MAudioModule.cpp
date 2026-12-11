#include "Audio/MSoundPlayer.h"
#include "Components/MComponentRegistry.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"

// The audio: the subsystem that plays the sounds of a scene
class MAudioModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        // Runs in the Late group, after the world module's flipbooks and tweens
        MSoundPlayer::RegisterSubsystem(Registries.Get<MComponentRegistry>());
    }
};

IMPLEMENT_MODULE(MAudioModule)
