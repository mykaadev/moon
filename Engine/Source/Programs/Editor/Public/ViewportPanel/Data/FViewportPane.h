#pragma once

#include "CoreMinimal.h"
#include "ViewportPanel/MEditorViewCamera.h"
#include "ViewportPanel/ViewportPanelTypes.h"
#include "World/MEntity.h"

// One pane of a split viewport: its own camera, and the size of its picture
struct FViewportPane final
{
    /** The pane's camera */
    MEditorViewCamera View{};

    /** The picture's size in pixels, from the last time the pane was drawn */
    FVector2 PictureSize{};

    /** The entity a click in this pane would select, outlined faintly here; none over the selection, a gizmo or while the view moves */
    MEntity HoveredEntity{};

    /** The mouse pixel HoveredEntity was found for */
    TOptional<FVector2> HoverPixel{};

    /** The serial of the world HoveredEntity belongs to */
    uint64 HoverWorld = 0;

    /** The editor's selection serial when HoveredEntity was found */
    uint64 HoverSelection = 0;

    /** The document's change count when HoveredEntity was found */
    uint64 HoverChanges = 0;
};
