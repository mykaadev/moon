#include "Components/MComponentRegistry.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "Physics3D/Components/Physics3DComponents.h"
#include "Physics3D/MPhysics3D.h"

// The 3D physics: its scene settings and the subsystem that steps them; its components register themselves
class MPhysics3DModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        MComponentRegistry& Types = Registries.GetRegistry<MComponentRegistry>();
        Types.RegisterSceneSettings<FPhysics3DSettings>();
        MPhysics3D::RegisterSubsystem(Types);
    }
};

IMPLEMENT_MODULE(MPhysics3DModule)
