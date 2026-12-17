#include "Rendering/MMaterial.h"

#include "Rendering/MTexture.h"
#include "Rendering/Vulkan/MVulkanAssetStore.h"

MMaterial::MMaterial(MVulkanAssetStore& InStore, const FMeshRange& InRange, TArray<TSharedPtr<MTexture>> InTextures)
    : Store(&InStore), Range(MakeUnique<FMeshRange>(InRange)), Textures(MoveTemp(InTextures))
{
}

MMaterial::~MMaterial()
{
    Store->ReleaseLater(*Range);
}
