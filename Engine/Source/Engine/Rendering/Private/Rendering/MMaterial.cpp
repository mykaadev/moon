#include "Rendering/MMaterial.h"

#include "Rendering/MTexture.h"
#include "Rendering/Vulkan/MVulkanAssetStore.h"

MMaterial::MMaterial(MVulkanAssetStore& InStore, const FMeshRange& InRange, TArray<TSharedPtr<MTexture>> InTextures,
    EMaterialKind InKind, const FWindSway& InWind)
    : Store(&InStore), Range(MakeUnique<FMeshRange>(InRange)), Kind(InKind), Wind(InWind), Textures(MoveTemp(InTextures))
{
}

MMaterial::~MMaterial()
{
    Store->ReleaseLater(*Range);
}
