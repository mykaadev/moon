#include "Blockout/Subsystems/SBlockoutSubsystem.h"
#include "Blockout/Types/BlockoutForms.h"
#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Core/Modules/Registries/MKindRegistry.h"
#include "World/Registries/MComponentRegistry.h"

// Meshes of flat faces to try out a level with, and the shapes of the module's Content folder
class MBlockoutModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        SBlockoutSubsystem::RegisterSubsystem(Registries.GetRegistry<MComponentRegistry>());
        MKindRegistry& Kinds = Registries.GetRegistry<MKindRegistry>();
        Kinds.Register<FBlockoutForm, FBlockoutBox>("Box");
        Kinds.Register<FBlockoutForm, FBlockoutRamp>("Ramp");
        Kinds.Register<FBlockoutForm, FBlockoutStairs>("Stairs");
        Kinds.Register<FBlockoutForm, FBlockoutCylinder>("Cylinder");
        Kinds.Register<FBlockoutForm, FBlockoutCone>("Cone");
        Kinds.Register<FBlockoutForm, FBlockoutArch>("Arch");
    }
};

IMPLEMENT_MODULE(MBlockoutModule)
