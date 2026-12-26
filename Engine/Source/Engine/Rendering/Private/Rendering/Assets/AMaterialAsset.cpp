#include "Rendering/Assets/AMaterialAsset.h"

#include "Rendering/Assets/ATextureAsset.h"
#include "Rendering/Vulkan/Objects/MVulkanAssetStore.h"

AMaterialAsset::AMaterialAsset(MVulkanAssetStore& InStore, const FMeshRange& InRange, TArray<TSharedPtr<ATextureAsset>> InTextures,
    EMaterialKind InKind, const FWindSway& InWind)
    : Store(&InStore), Range(MakeUnique<FMeshRange>(InRange)), Kind(InKind), Wind(InWind), Textures(MoveTemp(InTextures))
{
}

AMaterialAsset::~AMaterialAsset()
{
    Store->ReleaseLater(*Range);
}
