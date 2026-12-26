#pragma once

#include "Core/CoreMinimal.h"
#include "EditorFramework/Panels/Modes/MEditorMode.h"
#include "TerrainEditor/TerrainPanel/Types/FTerrainPanelData.h"

// Terrain mode: brushes that sculpt and paint the ground in the viewport, and clicks that put pieces on it
class MTerrainMode final : public MEditorMode
{
public: // Functions
    /** The mode's id */
    static constexpr FName ModeId = FName("Terrain");

    /** The mode of InEditor that works on InData, which the panel shows */
    MTerrainMode(class IEditorContext& InEditor, FTerrainPanelData& InData);

    void Enter() override;

    void Leave() override;

    void Update() override;

    bool HandleViewInput(const FToolViewInput& Input) override;

    void AddViewShapes(TArray<struct FDebugShape>& Out) const override;

private: // Variables
    /** The brush and the stroke going on */
    FTerrainPanelData& Data;
};
