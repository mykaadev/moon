#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Physics2D/Subsystems/SPhysics2DSubsystem.h"
#include "Physics2D/Types/FPhysics2DSettings.h"
#include "World/Registries/MComponentRegistry.h"

// The 2D physics: its scene settings and the subsystem that steps them; its components register themselves
class MPhysics2DModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        MComponentRegistry& Types = Registries.GetRegistry<MComponentRegistry>();
        Types.RegisterSceneSettings<FPhysics2DSettings>();
        SPhysics2DSubsystem::RegisterSubsystem(Types);
    }
};

IMPLEMENT_MODULE(MPhysics2DModule)
