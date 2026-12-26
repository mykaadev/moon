#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Assets/Types/FAssetSettings.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Core/Settings/Registries/MSettingRegistry.h"

// The asset files, their registry and their loading, with the loading settings
class MAssetsModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        FAssetsAssetTypes::Register(Registries.AddRegistry<MAssetTypeRegistry>());
        static_cast<void>(Registries.GetRegistry<MSettingRegistry>().Register<FAssetSettings>());
    }
};

IMPLEMENT_MODULE(MAssetsModule)
