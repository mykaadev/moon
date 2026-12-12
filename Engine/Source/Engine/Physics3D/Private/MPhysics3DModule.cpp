#include "Components/MComponentRegistry.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "Physics3D/MPhysics3D.h"

// The 3D physics: its components and the subsystem that steps them
class MPhysics3DModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        MComponentRegistry& Types = Registries.GetRegistry<MComponentRegistry>();
        MPhysics3D::RegisterComponents(Types);
        MPhysics3D::RegisterSubsystem(Types);
    }
};

IMPLEMENT_MODULE(MPhysics3DModule)
