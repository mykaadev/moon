#include "Assets/Registries/MAssetRegistry.h"
#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "EditorFramework/EditorRegistries/Registries/MAssetEditorRegistry.h"
#include "EditorFramework/EditorRegistries/Registries/MEditorModeRegistry.h"
#include "EditorFramework/EditorRegistries/Registries/MEditorToolRegistry.h"
#include "EditorFramework/EditorRegistries/Registries/MEntityKindRegistry.h"
#include "EditorFramework/EditorRegistries/Types/FPlacedEntity.h"
#include "Tiles/Components/CTileLayerComponent.h"
#include "TilesEditor/SetEditor/Objects/MTileSetEditor.h"
#include "TilesEditor/TilesPanel/Modes/MTilesMode.h"
#include "TilesEditor/TilesPanel/Tools/MTilesTool.h"
#include "World/Objects/MWorld.h"

// Tiles mode, which paints tile layers in the viewport, and the tab of tile sets
class MTilesEditorModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        FEntityKindDesc Layer = FEntityKindDesc::Of<CTileLayerComponent>("Tile Layer", 40);
        Layer.Icon = EUIIcon::Grid;
        Layer.bShows = true;
        Layer.bOutlinesHover = false;
        Registries.GetRegistry<MEntityKindRegistry>().Register(MoveTemp(Layer));
        FEditorToolDesc Tool;
        Tool.Id = MTilesTool::ToolId;
        Tool.Create = [](IEditorContext& Editor) -> TUniquePtr<MEditorTool> { return MakeUnique<MTilesTool>(Editor); };
        Registries.GetRegistry<MEditorToolRegistry>().Register(MoveTemp(Tool));
        FEditorModeDesc Mode;
        Mode.Id = MTilesMode::ModeId;
        Mode.Name = "Tiles";
        Mode.Description = "Paints levels of 2D scenes with the tiles of a set.";
        Mode.Icon = EUIIcon::Grid;
        Mode.Panel = MTilesTool::ToolId;
        Mode.Order = 30;
        Registries.GetRegistry<MEditorModeRegistry>().Register(MoveTemp(Mode));
        FAssetEditorDesc Set;
        Set.Type = "TileSet";
        Set.Create = [](IEditorContext& Editor, FAssetId Asset) -> TUniquePtr<MAssetEditor> { return MakeUnique<MTileSetEditor>(Editor, Asset); };
        Set.GetPlaced = [](IEditorContext&, const FAssetEntry& Entry) -> TOptional<FPlacedEntity>
        {
            FPlacedEntity Entity;
            Entity.Name = MAssetRegistry::GetDisplayName(Entry);
            Entity.AddComponent("TileLayer");
            Entity.SetText("TileLayer.TileSet", Entry.Id.ToString());
            return Entity;
        };
        Registries.GetRegistry<MAssetEditorRegistry>().Register(MoveTemp(Set));
    }
};

IMPLEMENT_MODULE(MTilesEditorModule)
