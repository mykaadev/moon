#include "Modules/FModuleContext.h"
#include "Modules/MModule.h"
#include "Physics3D/MPhysics3D.h"

// The 3D physics: its components and settings, and the subsystem that steps them
class MPhysics3DModule final : public MModule
{
public: // Functions
    void RegisterTypes(MComponentRegistry& Types) override
    {
        MPhysics3D::RegisterComponents(Types);
    }

    void Startup(const FModuleContext& Context) override
    {
        MPhysics3D::RegisterSubsystem(Context.Types, &Context.Jobs, &Context.Loader, Context.Debug);
    }
};

IMPLEMENT_MODULE(MPhysics3DModule)
