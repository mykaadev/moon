#include "Components/MComponentRegistry.h"
#include "Input/MFreeCamera.h"
#include "Input/MInput.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"

// The input: the session's input and the free camera behavior
class MInputModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        MInput::RegisterSubsystem(Registries.Get<MComponentRegistry>());
        Registries.Get<MComponentRegistry>().Register<MFreeCamera>();
    }
};

IMPLEMENT_MODULE(MInputModule)
