#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "ProceduralContent/Assembly/Types/FPieceSet.h"
#include "ProceduralContent/Noise/Types/NoiseTypes.h"
#include "World/Registries/MComponentRegistry.h"

// Procedural content: noise, fields, picking, scatter, tubes, placement and assembly. It registers the piece set and
// the noise as data types, so each can be a data file; its socket component registers itself
class MProceduralContentModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        MComponentRegistry& Types = Registries.GetRegistry<MComponentRegistry>();
        Types.RegisterStruct<FPieceSet>();
        Types.RegisterStruct<FNoiseSettings>();
    }
};

IMPLEMENT_MODULE(MProceduralContentModule)
