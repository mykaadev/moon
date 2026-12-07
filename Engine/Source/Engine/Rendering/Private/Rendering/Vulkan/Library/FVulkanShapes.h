#pragma once

#include "CoreMinimal.h"
#include "Rendering/Vulkan/VulkanSceneTypes.h"

// The lines, points and billboards drawn over a 3D scene: those that test the scene's depth go
// first, in its composite, and those on top last, over the target's 2D drawing
//
//     FVulkanShapes::Upload(Device, State, Slot, Scene.Shapes);
//     // ... inside the target's rendering ...
//     FVulkanShapes::Draw(Pass, 0, State.TestedShapes[Slot]);
class FVulkanShapes final
{
public: // Functions
    FVulkanShapes() = delete;

    /** Writes Shapes where the view State's drawing in the frame in flight Slot reads them */
    static void Upload(
        class MVulkanDevice& Device, FVulkanViewState& State, int32 Slot, TArrayView<const struct FDrawShape> Shapes);

    /** Copies Shapes into Out, those that test depth first and those on top after them, each in its order; gives how
     *  many test depth */
    static uint32 Write(TArrayView<const struct FDrawShape> Shapes, struct FDrawShape* Out);

    /** Records Count of the view's shapes of its last frame from First on, over the scene's part of the target, tested
     *  against the scene's depth */
    static void Draw(const FVulkanScenePass& Pass, uint32 First, uint32 Count);
};
