#pragma once

#include "Core/CoreMinimal.h"
#include "EditorFramework/Panels/Objects/MViewDrag.h"
#include "TerrainEditor/TerrainPanel/Types/FTerrainPanelData.h"

// Works the brush on a terrain for as long as the button is held: one stroke
class MTerrainDrag final : public MViewDrag
{
public: // Functions
    /** The stroke that LTerrainStrokesLibrary::Begin started in InData */
    MTerrainDrag(FTerrainPanelData& InData, class IEditorContext& InEditor);

    void Move(const FToolViewInput& Input) override;
    [[nodiscard]] bool Finish() override;
    void TakeBack() override;

private: // Variables
    /** The panel's data, with the brush and the stroke */
    FTerrainPanelData& Data;

    /** The editor */
    class IEditorContext& Editor;
};
