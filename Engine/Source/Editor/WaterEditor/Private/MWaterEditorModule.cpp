#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "TerrainEditor/TerrainPieces/Registries/MTerrainPieceRegistry.h"
#include "WaterEditor/WaterPieces/Libraries/LWaterPiecesLibrary.h"

// Lakes, rivers, oceans and waterfalls among the pieces that the Terrain panel puts on a terrain
class MWaterEditorModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        LWaterPiecesLibrary::RegisterPieces(Registries.GetRegistry<MTerrainPieceRegistry>());
    }
};

IMPLEMENT_MODULE(MWaterEditorModule)
