#include "Audio/MSoundPlayer.h"
#include "Modules/FModuleContext.h"
#include "Modules/MModule.h"

// The audio: the subsystem that plays the sounds of a scene
class MAudioModule final : public MModule
{
public: // Functions
    void Startup(const FModuleContext& Context) override
    {
        // Runs in the Late group, after the world module's flipbooks and tweens
        MSoundPlayer::RegisterSubsystem(Context.Types, Context.Audio, Context.AssetRegistry);
    }
};

IMPLEMENT_MODULE(MAudioModule)
