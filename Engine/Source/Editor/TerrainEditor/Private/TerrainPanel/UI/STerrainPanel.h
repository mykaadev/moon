#pragma once

#include "CoreMinimal.h"
#include "Panels/MEditorTool.h"
#include "TerrainPanel/Data/FTerrainPanelData.h"

// The Terrain panel: the brush that sculpts the ground in the viewport
class STerrainPanel final : public MEditorTool
{
public: // Functions
    /** The tool's id, and that of its panel */
    static constexpr FName ToolId = FName("Scene.Terrain");

    /** The panel of InEditor, with its commands */
    explicit STerrainPanel(class MEditorContext& InEditor);

    bool HandleViewInput(const FToolViewInput& Input) override;
    void AddViewShapes(TArray<struct FDebugShape>& Out) const override;

private: // Functions
    /** Draws the panel */
    void Draw();

    /** Draws the fields of the brush */
    void DrawBrush();

    /** Registers terrain.sculpt, terrain.brush and terrain.stroke */
    void RegisterCommands();

    /** Sets the brush to what Arguments say */
    TResult<FCommandResult> SetBrush(const class MCommandArguments& Arguments);

    /** Makes one stroke with the brush, as Arguments say */
    TResult<FCommandResult> MakeStroke(const class MCommandArguments& Arguments);

private: // Variables
    /** The editor */
    class MEditorContext& Editor;

    /** The brush and the stroke going on */
    FTerrainPanelData Data;
};
