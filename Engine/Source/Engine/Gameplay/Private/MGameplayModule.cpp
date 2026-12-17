#include "Cameras/MFollowCamera.h"
#include "Cameras/MFreeCamera.h"
#include "Characters/MCharacter.h"
#include "Characters/MPlayerControl.h"
#include "Components/MComponentRegistry.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "Movers/MMover.h"
#include "Movers/MSpinner.h"

// Ready-made parts of games, such as a character that walks and jumps
class MGameplayModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        MComponentRegistry& Components = Registries.GetRegistry<MComponentRegistry>();
        Components.Register<MCharacter>();
        Components.Register<MFollowCamera>();
        Components.Register<MFreeCamera>();
        Components.Register<MMover>();
        Components.Register<MPlayerControl>();
        Components.Register<MSpinner>();
    }
};

IMPLEMENT_MODULE(MGameplayModule)
