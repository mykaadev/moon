#pragma once

#include "Core/CoreMinimal.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"
#include "SplineEditor/SplinePanel/Types/FSplinePanelData.h"

// The Spline panel, and the handles of the selected spline in the viewport
class MSplineTool final : public MEditorTool
{
public: // Functions
    /** The tool's id, and that of its panel */
    static constexpr FName ToolId = FName("Scene.Spline");

    /** The panel of InEditor, with its commands */
    explicit MSplineTool(class IEditorContext& InEditor);

    bool HandleViewInput(const FToolViewInput& Input) override;
    void AddViewShapes(TArray<struct FDebugShape>& Out) const override;

private: // Functions
    /** Draws the panel */
    void Draw();

    /** Draws what the selected point of Entity's spline is */
    void DrawPoint(FEntity Entity);

    /** Registers spline.draw, spline.addPoint and spline.deletePoint */
    void RegisterCommands();

private: // Variables
    /** The editor */
    class IEditorContext& Editor;

    /** The handles, and the drag going on */
    FSplinePanelData Data;
};
