#include "Assets/MAssetTypes.h"
#include "Components/MComponentRegistry.h"
#include "Debug/MDebugCategories.h"
#include "Modules/MKindRegistry.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "Terrain/FTerrainAssetTypes.h"
#include "Terrain/Library/FAreas.h"
#include "Terrain/Modifiers/TerrainActions.h"
#include "Terrain/Modifiers/TerrainAreas.h"
#include "Terrain/MTerrain.h"
#include "Terrain/MTerrainSculpts.h"
#include "Terrain/Volumes/TerrainShapes.h"

// The terrain with its sculpts, modifiers and hole areas; its components register themselves
class MTerrainModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        MComponentRegistry& Types = Registries.GetRegistry<MComponentRegistry>();
        MTerrainSculpts::RegisterSubsystem(Types);
        MTerrain::RegisterSubsystem(Types);
        FTerrainAssetTypes::Register(Registries.GetRegistry<MAssetTypes>());
        MKindRegistry& Kinds = Registries.GetRegistry<MKindRegistry>();
        Kinds.Register<FTerrainArea, FTerrainCircleArea>("Circle");
        Kinds.Register<FTerrainArea, FTerrainBoxArea>("Box");
        Kinds.Register<FTerrainArea, FTerrainSplineArea>("AlongSpline");
        Kinds.Register<FTerrainArea, FTerrainInsideArea>("InsideSpline");
        Kinds.Register<FTerrainArea, FTerrainWholeArea>("Everywhere");
        Kinds.Register<FTerrainAction, FTerrainRaiseAction>("Raise");
        Kinds.Register<FTerrainAction, FTerrainFlattenAction>("Flatten");
        Kinds.Register<FTerrainAction, FTerrainCarveAction>("Carve");
        Kinds.Register<FTerrainAction, FTerrainNoiseAction>("Noise");
        Kinds.Register<FTerrainAction, FTerrainStampAction>("Stamp");
        Kinds.Register<FTerrainAction, FTerrainTerraceAction>("Terrace");
        Kinds.Register<FTerrainAction, FTerrainSmoothAction>("Smooth");
        Kinds.Register<FTerrainAction, FTerrainPaintAction>("Paint");
        Kinds.Register<FTerrainShape, FTerrainCaveShape>("Cave");
        Kinds.Register<FTerrainShape, FTerrainTunnelShape>("Tunnel");
        Kinds.Register<FTerrainShape, FTerrainArchShape>("Arch");
        Kinds.Register<FTerrainShape, FTerrainBoxShape>("Box");
        FAreas::RegisterCategory(Registries.GetRegistry<MDebugCategories>());
    }
};

IMPLEMENT_MODULE(MTerrainModule)
