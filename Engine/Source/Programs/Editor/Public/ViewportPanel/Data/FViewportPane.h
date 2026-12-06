#pragma once

#include "CoreMinimal.h"
#include "ViewportPanel/MEditorViewCamera.h"
#include "ViewportPanel/ViewportPanelTypes.h"

// One pane of a split viewport: its own camera, the size of its picture, and what is drawn over it
struct FViewportPane final
{
    /** The pane's camera */
    MEditorViewCamera View{};

    /** The picture's size in pixels, from the last time the pane was drawn */
    FVector2 PictureSize{};

    /** What is drawn over the picture while editing, made once each time the pane is drawn */
    FViewportOverlayView Overlay{};
};
