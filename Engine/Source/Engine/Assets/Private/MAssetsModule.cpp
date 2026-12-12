#include "Assets/Data/FAssetSettings.h"
#include "Assets/FAssetsAssetKinds.h"
#include "Assets/MAssetKinds.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "Settings/MSettings.h"

// The asset files, their registry and their loading: the module makes the registry of asset kinds
// with its own kinds, and registers the loading settings
class MAssetsModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        FAssetsAssetKinds::Register(Registries.Add<MAssetKinds>());
        static_cast<void>(Registries.Get<MSettings>().Register<FAssetSettings>({.Prefix = FString(FAssetSettings::Prefix), .Section = "Assets"}));
    }
};

IMPLEMENT_MODULE(MAssetsModule)
