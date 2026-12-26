#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/ViewportPanel/Types/FViewportData.h"
#include "Rendering/Assets/ATextureAsset.h"

// What a pane keeps to draw: its picture, its frozen culling view and its overlay
struct FViewportPaneRender final
{
    /** The picture the world is drawn into */
    TUniquePtr<class ATextureAsset> Picture;

    /** The view its camera culls by while culling is frozen, or unset */
    TOptional<FFrozenCulling> Frozen;

    /** What it draws over its picture in this frame */
    FViewportOverlayView Overlay;
};
