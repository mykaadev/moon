#include "Components/MComponentRegistry.h"
#include "Input/MFreeCamera.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"

// The input: the free camera behavior
class MInputModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override { Registries.Get<MComponentRegistry>().Register<MFreeCamera>(); }
};

IMPLEMENT_MODULE(MInputModule)
