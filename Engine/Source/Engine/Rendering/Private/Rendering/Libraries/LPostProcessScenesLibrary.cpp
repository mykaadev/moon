#include "Rendering/Libraries/LPostProcessScenesLibrary.h"

#include "Rendering/Types/FCameraView.h"
#include "Rendering/Types/RenderingTypes.h"

FPostProcessScene LPostProcessScenesLibrary::Make(const FSceneView& View, uint32 Depth, FVector2 Size, FVector2 Shift)
{
    FPostProcessScene Scene;
    Scene.Forward = View.GetForward();
    Scene.Depth = Depth;
    Scene.Right = View.GetPictureRight(Size);
    Scene.NearClip = LMathLibrary::Max(View.NearClip, 0.01f);
    Scene.Up = View.GetPictureUp(Size);
    Scene.OrthographicDepth = View.IsPerspective() ? 0.0f : FCameraView::OrthographicDepth;
    Scene.Eye = View.Eye;
    Scene.DepthSize = Size;
    Scene.Shift = Shift;
    return Scene;
}
