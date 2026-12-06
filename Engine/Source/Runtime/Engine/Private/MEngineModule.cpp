#include "Audio/MSoundPlayer.h"
#include "Components/MComponentRegistry.h"
#include "Flipbooks/MFlipbooks.h"
#include "Input/MFreeCamera.h"
#include "Modules/FModuleContext.h"
#include "Modules/MModule.h"
#include "Tweens/MTweens.h"

// The engine's own components and the scene subsystems that need its services
class MEngineModule final : public MModule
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
        MFlipbooks::RegisterSubsystem(Context.Types, Context.Assets);
        MTweens::RegisterSubsystem(Context.Types);
        MSoundPlayer::RegisterSubsystem(Context.Types, Context.Audio, Context.Assets);
    }
};

IMPLEMENT_MODULE(MEngineModule)
