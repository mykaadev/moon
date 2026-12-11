#include "Components/MComponentRegistry.h"
#include "Debug/MDebugCategories.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "Physics2D/Debug/FPhysics2DDebug.h"
#include "Physics2D/MPhysics2D.h"

// The 2D physics: its components, its debug categories, and the subsystem that steps them
class MPhysics2DModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        MComponentRegistry& Types = Registries.Get<MComponentRegistry>();
        MPhysics2D::RegisterComponents(Types);
        MPhysics2D::RegisterSubsystem(Types);
        FPhysics2DDebug::RegisterCategories(Registries.Get<MDebugCategories>());
    }
};

IMPLEMENT_MODULE(MPhysics2DModule)
