#pragma once

#include "CoreMinimal.h"
#include "Panels/MEditorTool.h"
#include "SplinePanel/Data/FSplinePanelData.h"

// The Spline panel, and the handles of the selected spline in the viewport
class SSplinePanel final : public MEditorTool
{
public: // Functions
    /** The tool's id, and that of its panel */
    static constexpr FName ToolId = FName("Scene.Spline");

    /** The panel of InEditor, with its commands */
    explicit SSplinePanel(class MEditorContext& InEditor);

    bool HandleViewInput(const FToolViewInput& Input) override;
    void AddViewShapes(TArray<struct FDebugShape>& Out) const override;

private: // Functions
    /** Draws the panel */
    void Draw();

    /** Draws what the selected point of Entity's spline is */
    void DrawPoint(MEntity Entity);

    /** Registers spline.draw, spline.addPoint and spline.deletePoint */
    void RegisterCommands();

private: // Variables
    /** The editor */
    class MEditorContext& Editor;

    /** The handles, and the drag going on */
    FSplinePanelData Data;
};
