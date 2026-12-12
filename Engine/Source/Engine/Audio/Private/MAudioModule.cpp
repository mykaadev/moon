#include "Assets/MAssetTypes.h"
#include "Audio/Data/FAudioSettings.h"
#include "Audio/FAudioAssetTypes.h"
#include "Audio/MAudio.h"
#include "Audio/MSoundPlayer.h"
#include "Components/MComponentRegistry.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "Settings/MSettings.h"

// The audio: the sound asset type, the session's audio, its volume settings, and the subsystem that plays the sounds of a scene
class MAudioModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        FAudioAssetTypes::Register(Registries.Get<MAssetTypes>());
        MAudio::RegisterSubsystem(Registries.Get<MComponentRegistry>());
        static_cast<void>(Registries.Get<MSettings>().Register<FAudioSettings>({.Prefix = FString(FAudioSettings::Prefix), .Section = "Audio"}));

        // Runs in the Late group, after the world module's flipbooks and tweens
        MSoundPlayer::RegisterSubsystem(Registries.Get<MComponentRegistry>());
    }
};

IMPLEMENT_MODULE(MAudioModule)
