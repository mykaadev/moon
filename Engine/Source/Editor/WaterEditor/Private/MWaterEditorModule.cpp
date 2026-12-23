#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "TerrainPieces/MTerrainPieces.h"
#include "WaterPieces/Library/FWaterPieces.h"

// Lakes, rivers, oceans and waterfalls among the pieces that the Terrain panel puts on a terrain
class MWaterEditorModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        FWaterPieces::RegisterPieces(Registries.GetRegistry<MTerrainPieces>());
    }
};

IMPLEMENT_MODULE(MWaterEditorModule)
