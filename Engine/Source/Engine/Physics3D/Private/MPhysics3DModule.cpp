#include "Components/MComponentRegistry.h"
#include "Modules/FModuleContext.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "Physics3D/Debug/FPhysics3DDebug.h"
#include "Physics3D/MPhysics3D.h"

// The 3D physics: its components and settings, and the subsystem that steps them
class MPhysics3DModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        MComponentRegistry& Types = Registries.Get<MComponentRegistry>();
        MPhysics3D::RegisterComponents(Types);
        MPhysics3D::RegisterSubsystem(Types);
    }

    void Startup(const FModuleContext& Context) override
    {
        if (Context.Debug != nullptr)
        {
            FPhysics3DDebug::AddCategories(*Context.Debug);
        }
    }
};

IMPLEMENT_MODULE(MPhysics3DModule)
