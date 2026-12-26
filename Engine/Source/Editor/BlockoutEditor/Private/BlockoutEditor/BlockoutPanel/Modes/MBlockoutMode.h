#pragma once

#include "BlockoutEditor/BlockoutPanel/Types/FBlockoutPanelData.h"
#include "Core/CoreMinimal.h"
#include "EditorFramework/Panels/Modes/MEditorMode.h"

// Blockout mode: draws shapes in the viewport, and picks and pulls the parts of blockout meshes
class MBlockoutMode final : public MEditorMode
{
public: // Functions
    /** The mode's id */
    static constexpr FName ModeId = FName("Blockout");

    /** The mode of InEditor that works on InData, which the panel shows */
    MBlockoutMode(class IEditorContext& InEditor, FBlockoutPanelData& InData);

    void Enter() override;

    void Leave() override;

    void Update() override;

    bool HandleViewInput(const FToolViewInput& Input) override;

    void AddViewShapes(TArray<struct FDebugShape>& Out) const override;

private: // Variables
    /** What is drawn and selected */
    FBlockoutPanelData& Data;
};
