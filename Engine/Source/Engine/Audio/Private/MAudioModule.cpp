#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Audio/Subsystems/SAudioSubsystem.h"
#include "Audio/Subsystems/SSoundPlayerSubsystem.h"
#include "Audio/Types/FAudioAssetTypes.h"
#include "Audio/Types/FAudioSettings.h"
#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "World/Registries/MComponentRegistry.h"

// The audio module: sound asset type, session audio, volume settings and the sound player
class MAudioModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        FAudioAssetTypes::Register(Registries.GetRegistry<MAssetTypeRegistry>());
        SAudioSubsystem::RegisterSubsystem(Registries.GetRegistry<MComponentRegistry>());
        static_cast<void>(Registries.GetRegistry<MSettingRegistry>().Register<FAudioSettings>());

        // Runs in the Late group, after the world module's flipbooks and tweens
        SSoundPlayerSubsystem::RegisterSubsystem(Registries.GetRegistry<MComponentRegistry>());
    }
};

IMPLEMENT_MODULE(MAudioModule)
