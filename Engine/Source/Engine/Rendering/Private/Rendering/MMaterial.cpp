#include "Rendering/MMaterial.h"

#include "Rendering/Vulkan/MVulkanAssetStore.h"

MMaterial::MMaterial(MVulkanAssetStore& InStore, const FMeshRange& InRange)
    : Store(&InStore), Range(MakeUnique<FMeshRange>(InRange))
{
}

MMaterial::~MMaterial()
{
    Store->ReleaseLater(*Range);
}
