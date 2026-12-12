#include "Assets/MAssetTypes.h"
#include "Components/MComponentRegistry.h"
#include "Developer/FInputDeveloper.h"
#include "Input/FInputAssetTypes.h"
#include "Input/MFreeCamera.h"
#include "Input/MInput.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"

// The input: the input actions asset type, the session's input, the free camera behavior and the developer tools
class MInputModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        FInputAssetTypes::Register(Registries.GetRegistry<MAssetTypes>());
        MInput::RegisterSubsystem(Registries.GetRegistry<MComponentRegistry>());
        Registries.GetRegistry<MComponentRegistry>().Register<MFreeCamera>();
        FInputDeveloper::Register(Registries);
    }
};

IMPLEMENT_MODULE(MInputModule)
