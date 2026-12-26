#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Core/Modules/Registries/MKindRegistry.h"
#include "Terrain/Libraries/LAreasLibrary.h"
#include "Terrain/Modifiers/Types/TerrainActions.h"
#include "Terrain/Modifiers/Types/TerrainAreas.h"
#include "Terrain/Subsystems/STerrainSculptsSubsystem.h"
#include "Terrain/Subsystems/STerrainSubsystem.h"
#include "Terrain/Types/FTerrainAssetTypes.h"
#include "Terrain/Volumes/Types/TerrainShapes.h"
#include "World/Debug/Registries/MDebugCategoryRegistry.h"
#include "World/Registries/MComponentRegistry.h"

// The terrain with its sculpts, modifiers and hole areas; its components register themselves
class MTerrainModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        MComponentRegistry& Types = Registries.GetRegistry<MComponentRegistry>();
        STerrainSculptsSubsystem::RegisterSubsystem(Types);
        STerrainSubsystem::RegisterSubsystem(Types);
        FTerrainAssetTypes::Register(Registries.GetRegistry<MAssetTypeRegistry>());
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
        LAreasLibrary::RegisterCategory(Registries.GetRegistry<MDebugCategoryRegistry>());
    }
};

IMPLEMENT_MODULE(MTerrainModule)
