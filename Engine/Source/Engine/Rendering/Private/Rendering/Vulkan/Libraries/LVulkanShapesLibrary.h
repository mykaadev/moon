#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Vulkan/Types/VulkanSceneTypes.h"

// Lines, points and billboards over a 3D scene, depth-tested first and those on top last
class LVulkanShapesLibrary final
{
public: // Functions
    LVulkanShapesLibrary() = delete;

    /** Writes Shapes where the view's drawing in the frame slot InFlight reads them */
    static void Upload(
        class MVulkanDevice& Device, FVulkanViewSlot& InFlight, TArrayView<const struct FDrawShape> Shapes);

    /** Copies Shapes into Out, depth-testing ones first; gives how many test depth */
    static uint32 Write(TArrayView<const struct FDrawShape> Shapes, struct FDrawShape* Out);

    /** Records Count of the view's shapes from First on, over the scene, tested against its depth */
    static void Draw(FVulkanScenePass& Pass, uint32 First, uint32 Count);

    /** Where shaders of Pass add shapes with DebugDraw.slang: an FShaderShapes, empty when a frame first asks. Ask only for what
     * is on, as it takes memory */
    [[nodiscard]] static VkDeviceAddress OpenShaderShapes(FVulkanScenePass& Pass);

    /** Readies the shapes that shaders added for drawing; nothing when none asked */
    static void CloseShaderShapes(FVulkanScenePass& Pass);

    /** Records the shapes that shaders added, over the scene; nothing when none asked */
    static void DrawShaderShapes(FVulkanScenePass& Pass);

private: // Functions
    /** Binds the pipeline of shapes for those at Shapes */
    static void Bind(FVulkanScenePass& Pass, VkDeviceAddress Shapes);

private: // Variables
    /** The most shapes that the shaders of a view add in a frame */
    static constexpr uint32 MostShaderShapes = 65536;
};
