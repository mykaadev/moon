#include "Assets/Data/FAssetSettings.h"
#include "Assets/FAssetsAssetTypes.h"
#include "Assets/MAssetTypes.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "Settings/MSettings.h"

// The asset files, their registry and their loading: the module makes the registry of asset types
// with its own types, and registers the loading settings
class MAssetsModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        FAssetsAssetTypes::Register(Registries.AddRegistry<MAssetTypes>());
        FSettingStructDesc SettingsDesc;
        SettingsDesc.Prefix = FString(FAssetSettings::Prefix);
        SettingsDesc.Section = "Assets";
        static_cast<void>(Registries.GetRegistry<MSettings>().Register<FAssetSettings>(SettingsDesc));
    }
};

IMPLEMENT_MODULE(MAssetsModule)
