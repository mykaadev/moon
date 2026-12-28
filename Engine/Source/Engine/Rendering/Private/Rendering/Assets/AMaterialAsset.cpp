#include "Rendering/Assets/AMaterialAsset.h"

#include "Assets/Meshes/Types/MeshesTypes.h"
#include "Rendering/Assets/ATextureAsset.h"
#include "Rendering/MaterialGraphs/Objects/MMaterialShader.h"
#include "Rendering/Vulkan/Objects/MVulkanAssetStore.h"

AMaterialAsset::AMaterialAsset(MVulkanAssetStore& InStore, const FMeshRange& InRange, TArray<TSharedPtr<ATextureAsset>> InTextures,
    const FMeshMaterial& Values, TSharedPtr<MMaterialShader> InShader)
    : Store(&InStore), Range(MakeUnique<FMeshRange>(InRange)), Kind(Values.Kind), Sides(Values.Sides),
      bMasked(Values.AlphaCutoff > 0.0f), Textures(MoveTemp(InTextures)), Shader(MoveTemp(InShader))
{
}

AMaterialAsset::~AMaterialAsset()
{
    Store->ReleaseLater(*Range);
}
