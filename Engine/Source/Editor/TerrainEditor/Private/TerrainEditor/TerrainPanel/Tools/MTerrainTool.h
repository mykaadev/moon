#pragma once

#include "Core/CoreMinimal.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"
#include "TerrainEditor/TerrainPanel/Types/FTerrainPanelData.h"
#include "TerrainEditor/TerrainPanel/Widgets/WTerrainPanelWidget.h"

// The Terrain panel: makes a terrain, sculpts and paints it in the viewport, and puts pieces such as roads on it
class MTerrainTool final : public MEditorTool
{
public: // Functions
    /** The tool's id, and that of its panel */
    static constexpr FName ToolId = FName("Scene.Terrain");

    /** The mode that the panel belongs to */
    static constexpr FName ModeId = FName("Terrain");

    /** The panel of InEditor, with its commands */
    explicit MTerrainTool(class IEditorContext& InEditor);

    void Update() override;

    bool HandleViewInput(const FToolViewInput& Input) override;

    void AddViewShapes(TArray<struct FDebugShape>& Out) const override;

    bool FindBounds(FEntity Entity, FVector& OutMin, FVector& OutMax) const override;

    /** The terrain whose surfaces show: the selected one, or the only one; invalid for neither */
    [[nodiscard]] FEntity FindPainted() const;

private: // Functions
    /** Registers terrain.create, terrain.add, terrain.sculpt, terrain.brush and terrain.stroke */
    void RegisterCommands();

    /** Registers terrain.create and terrain.add */
    void RegisterPieceCommands();

    /** Makes a flat terrain with a few plain surfaces, as Arguments say */
    TResult<FCommandResult> CreateTerrain(const class FCommandArguments& Arguments);

    /** Puts a piece on a terrain, or has the next click do it, as Arguments say */
    TResult<FCommandResult> AddPiece(const class FCommandArguments& Arguments);

    /** Sets the brush to what Arguments say */
    TResult<FCommandResult> SetBrush(const class FCommandArguments& Arguments);

    /** Makes one stroke with the brush, as Arguments say */
    TResult<FCommandResult> MakeStroke(const class FCommandArguments& Arguments);

private: // Variables
    /** The editor */
    class IEditorContext& Editor;

    /** The brush and the stroke going on */
    FTerrainPanelData Data;

    /** Draws the panel */
    WTerrainPanelWidget Widget;
};
