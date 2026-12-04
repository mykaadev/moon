#include "Rendering/MStaticMesh.h"

#include "Rendering/MTexture.h"
#include "Rendering/Vulkan/MVulkanDevice.h"

MStaticMesh::MStaticMesh(MVulkanDevice& InDevice)
    : Device(&InDevice)
{
}

MStaticMesh::~MStaticMesh()
{
    Device->ReleaseLater(MoveTemp(Vertices));
    Device->ReleaseLater(MoveTemp(Indices));
}
