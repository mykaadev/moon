#include "FMoonMinerTypes.h"
#include "Modules/MModule.h"

// The Moon Miner game's module: registers its components, behaviors and settings structs
class MMoonMinerModule final : public MModule
{
public: // Functions
    void RegisterTypes(MComponentRegistry& Types) override
    {
        FMoonMinerTypes::Register(Types);
    }
};

IMPLEMENT_MODULE(MMoonMinerModule)
