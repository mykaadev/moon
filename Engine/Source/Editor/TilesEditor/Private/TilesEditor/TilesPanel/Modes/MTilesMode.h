#pragma once

#include "Core/CoreMinimal.h"
#include "EditorFramework/Panels/Modes/MEditorMode.h"
#include "TilesEditor/TilesPanel/Types/FTilesPanelData.h"

// Tiles mode: the left button paints, erases, fills and picks the tiles of a layer
class MTilesMode final : public MEditorMode
{
public: // Functions
    /** The mode's id */
    static constexpr FName ModeId = FName("Tiles");

    /** The mode of InEditor that works on InData, which the panel shows */
    MTilesMode(class IEditorContext& InEditor, FTilesPanelData& InData);

    void Leave() override;

    void Update() override;

    bool HandleViewInput(const FToolViewInput& Input) override;

    void AddViewShapes(TArray<struct FDebugShape>& Out) const override;

private: // Variables
    /** The tool and the tiles that it paints */
    FTilesPanelData& Data;
};
