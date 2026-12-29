#include "Rendering/Assets/AMaterialAsset.h"

#include "Assets/Meshes/Types/MeshesTypes.h"
#include "Rendering/Assets/ATextureAsset.h"
#include "Rendering/MaterialGraphs/Objects/MMaterialShader.h"
#include "Rendering/MaterialGraphs/Types/MaterialGraphTypes.h"
#include "Rendering/Vulkan/Objects/MVulkanAssetStore.h"

AMaterialAsset::AMaterialAsset(MVulkanAssetStore& InStore, const FMaterialRange& InRange, TArray<TSharedPtr<ATextureAsset>> InTextures,
    const FMeshMaterial& Values, const FMaterialGraphUse& InGraph)
    : Store(&InStore), Range(MakeUnique<FMaterialRange>(InRange)), Kind(Values.Kind), Sides(Values.Sides),
      bMasked(Values.AlphaCutoff > 0.0f), Textures(MoveTemp(InTextures)), Shader(InGraph.Shader)
{
    // A graph says for itself what the surface is made of
    if (Shader.IsValid())
    {
        Kind = InGraph.Code->Kind;
        bMasked = InGraph.Code->bHoles;
        bHolesMove = InGraph.Code->bHolesMove;
    }
}

AMaterialAsset::~AMaterialAsset()
{
    Store->ReleaseLater(*Range);
}
