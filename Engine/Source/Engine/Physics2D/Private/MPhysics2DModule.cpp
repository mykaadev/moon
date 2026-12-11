#include "Components/MComponentRegistry.h"
#include "Modules/FModuleContext.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "Physics2D/Debug/FPhysics2DDebug.h"
#include "Physics2D/MPhysics2D.h"

// The 2D physics: its components and settings, and the subsystem that steps them
class MPhysics2DModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        MComponentRegistry& Types = Registries.Get<MComponentRegistry>();
        MPhysics2D::RegisterComponents(Types);
        MPhysics2D::RegisterSubsystem(Types);
    }

    void Startup(const FModuleContext& Context) override
    {
        if (Context.Debug != nullptr)
        {
            FPhysics2DDebug::AddCategories(*Context.Debug);
        }
    }
};

IMPLEMENT_MODULE(MPhysics2DModule)
