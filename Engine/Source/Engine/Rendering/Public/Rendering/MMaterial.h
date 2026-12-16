#pragma once

#include "Assets/FAssetsAssetTypes.h"
#include "Assets/TAssetRef.h"
#include "CoreMinimal.h"

// A material in GPU memory, which draws any mesh in place of the mesh's own ones. The renderer creates materials; game code
// names them by id on a Static Mesh, and the render assets load them
//
//     const TSharedPtr<MMaterial> Danger = Application.GetSubsystem<MRenderAssets>().FindMaterial(DangerId);
class MMaterial final
{
public: // Functions
    /** Gives its GPU memory back */
    ~MMaterial();

    MMaterial(const MMaterial&) = delete;
    MMaterial& operator=(const MMaterial&) = delete;

private:
    // The renderer creates materials, and its scenes draw with them
    friend class MRenderer;
    friend class MInstanceScene;

    /** The material placed at InRange in InStore */
    MMaterial(class MVulkanAssetStore& InStore, const struct FMeshRange& InRange);

private: // Variables
    /** The store that gives its space back */
    class MVulkanAssetStore* Store = nullptr;

    /** Where it lies in the GPU's material buffer */
    TUniquePtr<struct FMeshRange> Range;
};

// A reference to a material holds a Material asset
template <>
struct TAssetTypeName<MMaterial>
{
    static constexpr FName Name = FAssetsAssetTypes::Material;
};
