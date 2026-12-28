#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Audio/Types/FAudioAssetTypes.h"
#include "Audio/Types/FAudioSettings.h"
#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Core/Settings/Registries/MSettingRegistry.h"

// The audio module: the sound asset type and the volume settings
class MAudioModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        FAudioAssetTypes::Register(Registries.GetRegistry<MAssetTypeRegistry>());
        static_cast<void>(Registries.GetRegistry<MSettingRegistry>().Register<FAudioSettings>());
    }
};

IMPLEMENT_MODULE(MAudioModule)
