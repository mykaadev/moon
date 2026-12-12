#include "Components/MComponentRegistry.h"
#include "Developer/FInputDeveloper.h"
#include "Input/MFreeCamera.h"
#include "Input/MInput.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"

// The input: the session's input, the free camera behavior and the developer tools
class MInputModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        MInput::RegisterSubsystem(Registries.Get<MComponentRegistry>());
        Registries.Get<MComponentRegistry>().Register<MFreeCamera>();
        FInputDeveloper::Register(Registries);
    }
};

IMPLEMENT_MODULE(MInputModule)
