#pragma once

#include "Core/CoreMinimal.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"
#include "TilesEditor/TilesPanel/Modes/MTilesMode.h"
#include "TilesEditor/TilesPanel/Types/FTilesPanelData.h"
#include "TilesEditor/TilesPanel/Widgets/WTilesPanelWidget.h"

// The Tiles panel: makes a tile layer, and chooses the tiles that it is painted with in the viewport
class MTilesTool final : public MEditorTool
{
public: // Functions
    /** The tool's id, and that of its panel */
    static constexpr FName ToolId = FName("Scene.Tiles");

    /** The panel of InEditor, with its commands */
    explicit MTilesTool(class IEditorContext& InEditor);

    MEditorMode* GetMode() override { return &Mode; }

    bool FindBounds(FEntity Entity, FVector& OutMin, FVector& OutMax) const override;

private: // Functions
    /** Registers tiles.create, tiles.tool, tiles.brush, tiles.paint, tiles.fill and tiles.pick */
    void RegisterCommands();

    /** Makes an entity with an empty layer, as Arguments say */
    TResult<FCommandResult> CreateLayer(const class FCommandArguments& Arguments);

    /** Chooses the tool that Arguments name, and gives it the left button */
    TResult<FCommandResult> ChooseTool(const FCommandArguments& Arguments);

    /** Chooses the tiles to paint with, as Arguments say */
    TResult<FCommandResult> ChooseTiles(const FCommandArguments& Arguments);

    /** Fills a box or an area of a layer, as Arguments say */
    TResult<FCommandResult> Paint(const FCommandArguments& Arguments, bool bArea);

    /** Takes the tiles of a box of a layer to paint with */
    TResult<FCommandResult> PickTiles(const FCommandArguments& Arguments);

    /** The layer that Arguments name, or the one that is worked on */
    [[nodiscard]] TResult<FEntity> ReadLayer(const FCommandArguments& Arguments) const;

private: // Variables
    /** The editor */
    class IEditorContext& Editor;

    /** The tool and the tiles */
    FTilesPanelData Data;

    /** What the mode does in the viewport */
    MTilesMode Mode;

    /** Draws the panel */
    WTilesPanelWidget Widget;
};
