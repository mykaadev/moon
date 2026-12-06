#include "Modules/FModuleContext.h"
#include "Modules/MModule.h"
#include "Terrain/MScatter.h"
#include "Terrain/MTerrain.h"

// The height-map terrain and the scatter that places meshes on it: their components and subsystems
class MTerrainModule final : public MModule
{
public: // Functions
    void RegisterTypes(MComponentRegistry& Types) override
    {
        MTerrain::RegisterComponents(Types);
        MScatter::RegisterComponents(Types);
    }

    void Startup(const FModuleContext& Context) override
    {
        MTerrain::RegisterSubsystem(Context.Types, &Context.Jobs, &Context.Loader, Context.Debug);
        MScatter::RegisterSubsystem(Context.Types, Context.Settings);
    }
};

IMPLEMENT_MODULE(MTerrainModule)
