#include "Components/MComponentRegistry.h"
#include "Modules/FModuleContext.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "Physics2D/MPhysics2D.h"

// The 2D physics: its components and settings, and the subsystem that steps them
class MPhysics2DModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override { MPhysics2D::RegisterComponents(Registries.Get<MComponentRegistry>()); }

    void Startup(const FModuleContext& Context) override
    {
        MPhysics2D::RegisterSubsystem(Context.Types, &Context.Jobs, Context.Debug);
    }
};

IMPLEMENT_MODULE(MPhysics2DModule)
