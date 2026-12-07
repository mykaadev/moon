#include "Application/Library/FPhysicsShapes.h"

#include "Physics2D/Debug/FPhysics2DDebug.h"
#include "Physics3D/Debug/FPhysics3DDebug.h"
#include "Rendering/Data/FRenderFrame.h"

void FPhysicsShapes::AddToFrame(const MDebugDraw* Debug, MWorld& World, float Alpha, FRenderFrame& Frame)
{
    if (Debug == nullptr)
    {
        return;
    }
    FPhysics2DDebug::AddColliderShapes(*Debug, World, Alpha, Frame.DebugShapes);

    // The 3D physics draws only 3D lines
    const int32 Before = Frame.DebugShapes.Num();
    FPhysics3DDebug::AddColliderShapes(*Debug, World, Alpha, Frame.DebugShapes);
    Frame.bScene = Frame.bScene || Frame.DebugShapes.Num() > Before;
}
