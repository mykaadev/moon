#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "Input/Libraries/LInputDeveloperLibrary.h"
#include "Input/Types/FInputAssetTypes.h"
#include "Input/Types/FTouchSettings.h"

// The input: the input actions asset type, the touch settings and the developer tools
class MInputModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        FInputAssetTypes::Register(Registries.GetRegistry<MAssetTypeRegistry>());
        static_cast<void>(Registries.GetRegistry<MSettingRegistry>().Register<FTouchSettings>());
        LInputDeveloperLibrary::Register(Registries);
    }
};

IMPLEMENT_MODULE(MInputModule)
