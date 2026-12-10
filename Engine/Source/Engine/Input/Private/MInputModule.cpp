#include "Components/MComponentRegistry.h"
#include "Input/MFreeCamera.h"
#include "Modules/MModule.h"

// The input: the free camera behavior
class MInputModule final : public MModule
{
public: // Functions
    void RegisterTypes(MComponentRegistry& Types) override { Types.Register<MFreeCamera>(); }
};

IMPLEMENT_MODULE(MInputModule)
