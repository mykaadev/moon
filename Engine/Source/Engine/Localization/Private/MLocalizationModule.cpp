#include "Assets/MAssetTypes.h"
#include "Components/MComponentRegistry.h"
#include "Localization/Data/FTextSettings.h"
#include "Localization/FLocalizationAssetTypes.h"
#include "Localization/MLocalization.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "Settings/MSettings.h"

// The languages of the game: the language asset type, the session's localization and its settings
class MLocalizationModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        FLocalizationAssetTypes::Register(Registries.GetRegistry<MAssetTypes>());
        MLocalization::RegisterSubsystem(Registries.GetRegistry<MComponentRegistry>());
        static_cast<void>(Registries.GetRegistry<MSettings>().Register<FTextSettings>());
    }
};

IMPLEMENT_MODULE(MLocalizationModule)
