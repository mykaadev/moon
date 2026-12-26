#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "Localization/Subsystems/SLocalizationSubsystem.h"
#include "Localization/Types/FLocalizationAssetTypes.h"
#include "Localization/Types/FTextSettings.h"
#include "World/Registries/MComponentRegistry.h"

// The languages of the game: the language asset type, the session's localization and its settings
class MLocalizationModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        FLocalizationAssetTypes::Register(Registries.GetRegistry<MAssetTypeRegistry>());
        SLocalizationSubsystem::RegisterSubsystem(Registries.GetRegistry<MComponentRegistry>());
        static_cast<void>(Registries.GetRegistry<MSettingRegistry>().Register<FTextSettings>());
    }
};

IMPLEMENT_MODULE(MLocalizationModule)
