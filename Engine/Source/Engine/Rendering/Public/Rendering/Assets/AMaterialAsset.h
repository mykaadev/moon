#pragma once

#include "Assets/Materials/Types/MaterialsTypes.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Assets/Types/TAssetRef.h"
#include "Core/CoreMinimal.h"

// A material in GPU memory that draws any mesh in place of its own
class AMaterialAsset final
{
public: // Functions
    /** Gives its GPU memory back */
    ~AMaterialAsset();

    AMaterialAsset(const AMaterialAsset&) = delete;
    AMaterialAsset& operator=(const AMaterialAsset&) = delete;

    /** True when a graph says how it looks, whose shader is there */
    [[nodiscard]] bool HasGraph() const { return Shader.IsValid(); }

private:
    // The renderer creates materials, and its scenes draw with them
    friend class MRenderer;
    friend class MInstanceScene;

    /** The material Values placed at InRange in InStore, which shows InTextures and draws as InGraph says */
    AMaterialAsset(class MVulkanAssetStore& InStore, const struct FMaterialRange& InRange,
        TArray<TSharedPtr<class ATextureAsset>> InTextures, const struct FMeshMaterial& Values, const struct FMaterialGraphUse& InGraph);

private: // Variables
    /** The store that gives its space back */
    class MVulkanAssetStore* Store = nullptr;

    /** Where it lies in the GPU's material buffer */
    TUniquePtr<struct FMaterialRange> Range;

    /** What it is made of */
    EMaterialKind Kind = EMaterialKind::Solid;

    /** Which sides of a mesh it shows */
    EMaterialSides Sides = EMaterialSides::Mesh;

    /** True when it has holes */
    bool bMasked = false;

    /** True when these change with the time or the eye */
    bool bHolesMove = false;

    /** The scene values that these follow, by the places of MSceneValuePlaces */
    TArray<int32> HoleValues;

    /** Its images, shared with whatever else shows them */
    TArray<TSharedPtr<class ATextureAsset>> Textures;

    /** The shader of its graph, shared with other materials; null without one */
    TSharedPtr<class MMaterialShader> Shader;
};

// A reference to a material holds a Material asset
template <>
struct TAssetTypeName<AMaterialAsset>
{
    static constexpr FName Name = FAssetsAssetTypes::Material;
};
