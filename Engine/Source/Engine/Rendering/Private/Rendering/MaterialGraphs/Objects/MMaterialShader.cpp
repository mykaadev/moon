#include "Rendering/MaterialGraphs/Objects/MMaterialShader.h"

#include "Rendering/Vulkan/Objects/MVulkanAssetStore.h"

MMaterialShader::MMaterialShader(MVulkanAssetStore& InStore)
    : Store(InStore)
{
}

MMaterialShader::~MMaterialShader()
{
    if (IsReady())
    {
        Store.ReleaseGraphLater(Number);
    }
}
