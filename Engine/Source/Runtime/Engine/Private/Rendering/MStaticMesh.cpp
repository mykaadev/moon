#include "Rendering/MStaticMesh.h"

#include "Rendering/Data/FDrawList.h"
#include "Rendering/MTexture.h"
#include "Rendering/Vulkan/MVulkanDevice.h"

MStaticMesh::MStaticMesh(MVulkanDevice& InDevice)
    : Device(&InDevice)
{
}

MStaticMesh::~MStaticMesh()
{
    if (Range.IsValid())
    {
        Device->ReleaseLater(*Range);
    }
}
