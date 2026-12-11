#include "Components/MComponentRegistry.h"
#include "Flipbooks/MFlipbooks.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "Tweens/MTweens.h"

// The worlds and scenes: the registry of component types, the flipbook component, and the
// flipbook and tween subsystems
class MWorldModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        MComponentRegistry& Types = Registries.Add<MComponentRegistry>();
        MFlipbooks::RegisterComponents(Types);

        // Both run in the Late group, in this order, so tweens see this step's flipbook frames
        MFlipbooks::RegisterSubsystem(Types);
        MTweens::RegisterSubsystem(Types);
    }
};

IMPLEMENT_MODULE(MWorldModule)
