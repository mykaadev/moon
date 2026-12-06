#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "Jobs/JobsTypes.h"

// Loads the textures and meshes of the project by id. Each texture is loaded once: loading it
// again returns the same object while anything still holds it. The CPU data of meshes and
// height maps comes from its loader. Textures and meshes whose files change reload in place
//
//     TResult<TSharedPtr<MTexture>> Ship = Application.GetRenderAssets().LoadTexture(ShipId);
//     if (Ship.IsError()) { FLog::Error(LogGame, "{}", Ship.GetError().Message); }
class MRenderAssets final
{
public: // Functions
    /**
     * Loads the textures and meshes of InRegistry, which must outlive it, through InRenderer; textures are decoded on
     * InJobs's workers
     */
    MRenderAssets(const class MAssetRegistry& InRegistry, class MRenderer& InRenderer, class MJobSystem& InJobs);

    /** Waits for the decodes still running, and releases the cache */
    ~MRenderAssets();

    MRenderAssets(const MRenderAssets&) = delete;
    MRenderAssets& operator=(const MRenderAssets&) = delete;

    /** The texture of the image asset Id, loaded now if it is not loaded yet */
    [[nodiscard]] TResult<TSharedPtr<class MTexture>> LoadTexture(FAssetId Id);

    /**
     * Starts loading the texture Id on a worker, unless it is loaded, loading or failed. FindTexture has it a few
     * frames later
     */
    void RequestTexture(FAssetId Id);

    /** The texture Id when it is loaded, else null */
    [[nodiscard]] TSharedPtr<class MTexture> FindTexture(FAssetId Id) const;

    /**
     * Reloads the textures and meshes whose files changed, and turns the images that workers decoded into textures. The
     * application calls it once per frame, on the main thread, after the registry found the changes
     */
    void Update();

    /** The mesh of the asset Id, read now if it is not loaded yet */
    [[nodiscard]] TResult<TSharedPtr<class MStaticMesh>> LoadMesh(FAssetId Id);

    /**
     * Starts reading the mesh Id on a worker, unless it is loaded, loading or failed. FindMesh has it a few frames
     * later
     */
    void RequestMesh(FAssetId Id);

    /** The mesh Id when it is loaded, else null */
    [[nodiscard]] TSharedPtr<class MStaticMesh> FindMesh(FAssetId Id) const;

    /**
     * How many loaded meshes were replaced by a new reading of their changed files, so whoever keeps meshes knows to
     * find them again
     */
    [[nodiscard]] uint32 GetMeshReloads() const { return MeshReloads; }

    /** True while a worker is still reading a texture or a mesh */
    [[nodiscard]] bool IsLoading() const;

    /** The CPU data of meshes and height maps, shared by drawing, physics and tools */
    [[nodiscard]] class MAssetLoader& GetLoader() { return *Loader; }

    /** The index of every asset of the project */
    [[nodiscard]] const class MAssetRegistry& GetRegistry() const { return Registry; }

private:
    /** What a decoded image becomes */
    enum class ETextureUse : uint8
    {
        /** A texture on its own, such as a sprite's */
        Sprite,

        /** An image a mesh's material names, with its smaller sizes, holding display-encoded color */
        MeshColor,

        /** An image a mesh's material names, with its smaller sizes, holding linear values */
        MeshLinear,
    };

    /** A texture that a worker is decoding: the job, and what it hands back */
    struct FPendingTexture final
    {
        /** The asset */
        FAssetId Id;

        /** The decoding job */
        FJobHandle Job;

        /** The decoded image or the error, written by the job, read once it is done */
        TSharedPtr<struct FTextureDecode> Result;

        /** True when the texture is loaded already and takes the new image in place */
        bool bReload = false;

        /** What the image becomes */
        ETextureUse Use = ETextureUse::Sprite;
    };

    /** Turns the images that workers decoded into textures */
    void FinishTextures();

    /** Keeps Texture, decoded for Pending: as a mesh texture, as the new image of a reloaded one, or as a texture */
    void KeepTexture(const FPendingTexture& Pending, TUniquePtr<class MTexture> Texture);

    /** Turns the meshes whose data and images are read into meshes */
    void FinishMeshes();

    /** A mesh of the asset Id from Data and its embedded Images, its materials reading the loaded image assets */
    [[nodiscard]] TResult<TUniquePtr<class MStaticMesh>> MakeMesh(
        FAssetId Id, const struct FMeshData& Data, TArrayView<const struct FImage> Images) const;

    /** The file name of the asset Id, such as "Rover.glb", which names its GPU objects; its id when it has no file */
    [[nodiscard]] FString GetDisplayName(FAssetId Id) const;

    /**
     * Starts decoding each image asset that Data's materials name and that is not loaded, loading or failed; the ones
     * still to come
     */
    TArray<FAssetId> RequestMeshTextures(const struct FMeshData& Data);

    /** The image asset Id as a mesh's materials read it, display-encoded with bSrgb, when it is loaded, else null */
    [[nodiscard]] TSharedPtr<class MTexture> FindMeshTexture(FAssetId Id, bool bSrgb) const;

    /**
     * Decodes the texture Id from its file on a worker, for Use; with bReload, the texture that is loaded takes the new
     * image
     */
    void StartDecode(FAssetId Id, FStringView Path, ETextureUse Use, bool bReload);

    /** Reloads the textures and meshes whose files changed */
    void ApplyChanges();

private: // Variables
    /** Creates the textures and fonts */
    class MRenderer& Renderer;

    /** Decodes textures off the main thread */
    class MJobSystem& Jobs;

    /** Textures loaded by request, kept while the manager lives */
    TMap<FAssetId, TSharedPtr<class MTexture>> RequestedTextures;

    /** Textures being decoded */
    TArray<FPendingTexture> PendingTextures;

    /** Textures that failed to load, so they are not requested again */
    TSet<FAssetId> FailedTextures;

    /** The index of every asset of the project */
    const class MAssetRegistry& Registry;

    /** Reads and shares the CPU data of meshes and height maps */
    TUniquePtr<class MAssetLoader> Loader;

    /** Loaded textures, by asset */
    TMap<FAssetId, TWeakPtr<class MTexture>> Textures;

    /**
     * Image assets that meshes' materials name, with their smaller sizes, as display-encoded color and as linear
     * values, kept while the manager lives
     */
    TMap<FAssetId, TSharedPtr<class MTexture>> ColorMeshTextures;
    TMap<FAssetId, TSharedPtr<class MTexture>> LinearMeshTextures;

    /** Loaded meshes, by asset, kept while the manager lives */
    TMap<FAssetId, TSharedPtr<class MStaticMesh>> Meshes;

    /** Meshes whose data and images the loader is reading */
    TArray<FAssetId> PendingMeshes;

    /** Meshes that failed to load, so they are not requested again */
    TSet<FAssetId> FailedMeshes;

    /** How many loaded meshes were replaced by a new reading */
    uint32 MeshReloads = 0;
};
