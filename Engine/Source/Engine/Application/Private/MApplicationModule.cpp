#include "Audio/MSoundPlayer.h"
#include "Components/MComponentRegistry.h"
#include "Flipbooks/MFlipbooks.h"
#include "Input/MFreeCamera.h"
#include "Modules/FModuleContext.h"
#include "Modules/MModule.h"
#include "Tweens/MTweens.h"

// The application's own components and the scene subsystems that need its services
class MApplicationModule final : public MModule
{
public: // Functions
    void RegisterTypes(MComponentRegistry& Types) override
    {
        MFlipbooks::RegisterComponents(Types);
        Types.Register<MFreeCamera>();
    }

    void Startup(const FModuleContext& Context) override
    {
        // The three run in the Late group, in this order: tweens see this step's flipbook frames
        MFlipbooks::RegisterSubsystem(Context.Types, Context.Flipbooks);
        MTweens::RegisterSubsystem(Context.Types);
        MSoundPlayer::RegisterSubsystem(Context.Types, Context.Audio, Context.AssetRegistry);
    }
};

IMPLEMENT_MODULE(MApplicationModule)
