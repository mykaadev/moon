#include "UI/Types/FUICanvasView.h"

void FUICanvasView::ZoomAt(FVector2 Position, FVector2 Room, float NewZoom)
{
    const FVector2 Kept = ToContent(Position, Room);
    Zoom = NewZoom;
    Center = Kept - (Position - Room * 0.5f) * (1.0f / Zoom);
}
