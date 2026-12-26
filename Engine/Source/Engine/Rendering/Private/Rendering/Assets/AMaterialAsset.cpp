#include "Rendering/Assets/AMaterialAsset.h"

#include "Assets/Meshes/Types/MeshesTypes.h"
#include "Rendering/Assets/ATextureAsset.h"
#include "Rendering/Vulkan/Objects/MVulkanAssetStore.h"

AMaterialAsset::AMaterialAsset(MVulkanAssetStore& InStore, const FMeshRange& InRange, TArray<TSharedPtr<ATextureAsset>> InTextures,
    const FMeshMaterial& Values)
    : Store(&InStore), Range(MakeUnique<FMeshRange>(InRange)), Kind(Values.Kind), Sides(Values.Sides),
      bMasked(Values.AlphaCutoff > 0.0f), Wind(Values.Wind), Textures(MoveTemp(InTextures))
{
}

AMaterialAsset::~AMaterialAsset()
{
    Store->ReleaseLater(*Range);
}
