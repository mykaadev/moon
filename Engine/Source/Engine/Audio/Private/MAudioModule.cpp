#include "Assets/MAssetTypes.h"
#include "Audio/Data/FAudioSettings.h"
#include "Audio/FAudioAssetTypes.h"
#include "Audio/MAudio.h"
#include "Audio/MSoundPlayer.h"
#include "Components/MComponentRegistry.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "Settings/MSettings.h"

// The audio module: sound asset type, session audio, volume settings and the sound player
class MAudioModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        FAudioAssetTypes::Register(Registries.GetRegistry<MAssetTypes>());
        MAudio::RegisterSubsystem(Registries.GetRegistry<MComponentRegistry>());
        static_cast<void>(Registries.GetRegistry<MSettings>().Register<FAudioSettings>());

        // Runs in the Late group, after the world module's flipbooks and tweens
        MSoundPlayer::RegisterSubsystem(Registries.GetRegistry<MComponentRegistry>());
    }
};

IMPLEMENT_MODULE(MAudioModule)
