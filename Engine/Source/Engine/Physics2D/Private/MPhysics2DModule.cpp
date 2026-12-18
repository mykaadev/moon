#include "Components/MComponentRegistry.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "Physics2D/Components/Physics2DComponents.h"
#include "Physics2D/MPhysics2D.h"

// The 2D physics: its scene settings and the subsystem that steps them; its components register themselves
class MPhysics2DModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        MComponentRegistry& Types = Registries.GetRegistry<MComponentRegistry>();
        Types.RegisterSceneSettings<FPhysics2DSettings>();
        MPhysics2D::RegisterSubsystem(Types);
    }
};

IMPLEMENT_MODULE(MPhysics2DModule)
