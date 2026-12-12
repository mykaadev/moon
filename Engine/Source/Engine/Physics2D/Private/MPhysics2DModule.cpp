#include "Components/MComponentRegistry.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "Physics2D/MPhysics2D.h"

// The 2D physics: its components and the subsystem that steps them
class MPhysics2DModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        MComponentRegistry& Types = Registries.GetRegistry<MComponentRegistry>();
        MPhysics2D::RegisterComponents(Types);
        MPhysics2D::RegisterSubsystem(Types);
    }
};

IMPLEMENT_MODULE(MPhysics2DModule)
