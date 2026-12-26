#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Types/FRenderFrame.h"

// Makes what the views of the editor draw in 3D
class LEditorViewsLibrary final
{
public: // Functions
    LEditorViewsLibrary() = delete;

    /** A frame of World seen by View in Mode, with the scene's lighting or defaults */
    [[nodiscard]] static FRenderFrame MakeFrame(class MWorld& World, const class MEditorViewCamera& View, FVector2 PictureSize, const struct FRenderViewDesc& Mode);

    /** Lights Scene with the editor's own sun and even sky, and draws no sky behind it */
    static void SetDefaultLight(FSceneView& Scene);
};
