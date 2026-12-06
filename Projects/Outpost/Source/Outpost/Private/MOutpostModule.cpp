#include "FOutpostTypes.h"
#include "Modules/MModule.h"

// The Outpost game's module: registers its components, behaviors and settings structs
class MOutpostModule final : public MModule
{
public: // Functions
    void RegisterTypes(MComponentRegistry& Types) override
    {
        FOutpostTypes::Register(Types);
    }
};

IMPLEMENT_MODULE(MOutpostModule)
