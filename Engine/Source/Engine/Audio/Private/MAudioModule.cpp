#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Audio/Subsystems/SSoundPlayerSubsystem.h"
#include "Audio/Types/FAudioAssetTypes.h"
#include "Audio/Types/FAudioSettings.h"
#include "Audio/Types/FSoundSettings.h"
#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "World/Debug/Registries/MDebugCategoryRegistry.h"
#include "World/Registries/MComponentRegistry.h"

// The audio module: the sound asset type, the volume settings and what a scene does to its sounds
class MAudioModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        FAudioAssetTypes::Register(Registries.GetRegistry<MAssetTypeRegistry>());
        static_cast<void>(Registries.GetRegistry<MSettingRegistry>().Register<FAudioSettings>());
        Registries.GetRegistry<MComponentRegistry>().RegisterSceneSettings<FSoundSettings>();
        SSoundPlayerSubsystem::RegisterCategory(Registries.GetRegistry<MDebugCategoryRegistry>());
    }
};

IMPLEMENT_MODULE(MAudioModule)
