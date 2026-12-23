#include "Rendering/MMaterial.h"

#include "Rendering/MTexture.h"
#include "Rendering/Vulkan/MVulkanAssetStore.h"

MMaterial::MMaterial(MVulkanAssetStore& InStore, const FMeshRange& InRange, TArray<TSharedPtr<MTexture>> InTextures,
    EMaterialKind InKind)
    : Store(&InStore), Range(MakeUnique<FMeshRange>(InRange)), Kind(InKind), Textures(MoveTemp(InTextures))
{
}

MMaterial::~MMaterial()
{
    Store->ReleaseLater(*Range);
}
