#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Physics3D/Subsystems/SPhysics3DSubsystem.h"
#include "Physics3D/Types/FPhysics3DSettings.h"
#include "World/Registries/MComponentRegistry.h"

// The 3D physics: its scene settings and the subsystem that steps them; its components register themselves
class MPhysics3DModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        MComponentRegistry& Types = Registries.GetRegistry<MComponentRegistry>();
        Types.RegisterSceneSettings<FPhysics3DSettings>();
        SPhysics3DSubsystem::RegisterSubsystem(Types);
    }
};

IMPLEMENT_MODULE(MPhysics3DModule)
