#include "Components/MComponentRegistry.h"
#include "Debug/MDebugCategories.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "Physics3D/Debug/FPhysics3DDebug.h"
#include "Physics3D/MPhysics3D.h"

// The 3D physics: its components, its debug categories, and the subsystem that steps them
class MPhysics3DModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        MComponentRegistry& Types = Registries.Get<MComponentRegistry>();
        MPhysics3D::RegisterComponents(Types);
        MPhysics3D::RegisterSubsystem(Types);
        FPhysics3DDebug::RegisterCategories(Registries.Get<MDebugCategories>());
    }
};

IMPLEMENT_MODULE(MPhysics3DModule)
