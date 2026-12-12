#include "Assets/Data/FAssetSettings.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "Settings/MSettings.h"

// The asset files, their registry and their loading: the module registers the loading settings
class MAssetsModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        static_cast<void>(Registries.Get<MSettings>().Register<FAssetSettings>({.Prefix = FString(FAssetSettings::Prefix), .Section = "Assets"}));
    }
};

IMPLEMENT_MODULE(MAssetsModule)
