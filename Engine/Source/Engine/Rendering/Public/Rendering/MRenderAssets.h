#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "Jobs/JobsTypes.h"
#include "Materials/Data/FMaterial.h"
#include "World/MSubsystem.h"

// Loads the textures, meshes and materials of the project by id. Each texture is loaded once: loading it again returns the same
// object while anything still holds it. The CPU data of meshes and height maps comes from its loader. Textures, meshes
// and materials whose files change reload in place. A subsystem of the session, which takes the changes and the decoded
// images before each frame draws
//
//     TResult<TSharedPtr<MTexture>> Ship = Application.GetSubsystem<MRenderAssets>().LoadTexture(ShipId);
//     if (Ship.IsError()) { FLog::Error(LogGame, "{}", Ship.GetError().Message); }
class MRenderAssets final : public MSubsystem
{
public: // Functions
    /** Registers the manager with Types as a subsystem of the session, run before each frame draws */
    static void RegisterSubsystem(class MComponentRegistry& Types);

    /** Finds the session's renderer, jobs, asset registry and asset loader, which outlive it */
    void Initialize(class MSession& Session) override;

    /** Waits for the decodes still running, and releases the cache */
    ~MRenderAssets() override;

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
     * Reloads the textures, meshes and materials whose files changed, and turns the images that workers decoded into textures. Runs
     * once per frame, on the main thread, after the registry found the changes
     */
    void OnFrame(float DeltaTime) override;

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
     * The material Id, read the first time and kept; null, after logging why, when it cannot be read. One that is based
     * on others has their values too
     */
    [[nodiscard]] TSharedPtr<class MMaterial> FindMaterial(FAssetId Id);

    /** The values of the material Id, as FindMaterial reads them; null when it cannot be read */
    [[nodiscard]] const FMaterial* FindMaterialValues(FAssetId Id);

    /** Draws the material Id with Values from now on, such as while a tool changes them, until a file of a material changes */
    void ShowMaterial(FAssetId Id, const FMaterial& Values);

    /**
     * How many loaded meshes and materials were replaced, such as by a new reading of their changed files, so whoever
     * keeps them knows to find them again
     */
    [[nodiscard]] uint32 GetReloads() const { return Reloads; }

    /** True while a worker is still reading a texture or a mesh */
    [[nodiscard]] bool IsLoading() const;

    /** The CPU data of meshes and height maps, shared by drawing, physics and tools */

    /** The index of every asset of the project */
    [[nodiscard]] const class MAssetRegistry& GetRegistry() const { return *Registry; }

private: // Types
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

    /** A kept texture's name: its asset and what its image became */
    struct FTextureKey final
    {
        /** Constructor */
        FTextureKey() = default;

        /** Constructor */
        FTextureKey(FAssetId InId, ETextureUse InUse)
            : Id(InId)
            , Use(InUse)
        {
        }

        /** The asset */
        FAssetId Id;

        /** What the image became */
        ETextureUse Use = ETextureUse::Sprite;

        /** True when both name the same asset for the same use */
        [[nodiscard]] bool operator==(const FTextureKey& Other) const = default;

        /** The key's hash, for maps */
        [[nodiscard]] uint64 GetTypeHash() const { return HashCombine(Id.GetTypeHash(), static_cast<uint64>(Use)); }
    };

    /** A material as it was read, and in GPU memory */
    struct FLoadedMaterial final
    {
        /** Its values, those of the materials it is based on included */
        FMaterial Values;

        /** The material; null when it cannot be read */
        TSharedPtr<class MMaterial> Material;

        /** Why it cannot be read, so the log says it once */
        FString Error;
    };

private: // Functions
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
    [[nodiscard]] FString GetDebugName(FAssetId Id) const;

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

    /** Reloads the textures, meshes and materials whose files changed */
    void ApplyChanges();

    /** Reads every loaded material again, since any may be based on a changed one, and replaces those that differ */
    void ReloadMaterials();

    /** Makes Loaded the material that Read holds, unless it has the same values already; true when it is another one now */
    bool SetMaterial(FLoadedMaterial& Loaded, const TResult<FMaterial>& Read);

private: // Variables
    /** Creates the textures and fonts */
    class MRenderer* Renderer = nullptr;

    /** Decodes textures off the main thread */
    class MJobSystem* Jobs = nullptr;

    /** The index of every asset of the project */
    const class MAssetRegistry* Registry = nullptr;

    /** Reads and shares the CPU data of meshes and height maps */
    class MAssetLoader* Loader = nullptr;

    /** Loaded textures, by asset, while anything holds them */
    TMap<FAssetId, TWeakPtr<class MTexture>> Textures;

    /**
     * Textures loaded by request, and the images meshes' materials name with their smaller sizes, by asset and use, kept
     * while the manager lives
     */
    TMap<FTextureKey, TSharedPtr<class MTexture>> KeptTextures;

    /** Textures being decoded */
    TArray<FPendingTexture> PendingTextures;

    /** Textures that failed to load, so they are not requested again */
    TSet<FAssetId> FailedTextures;

    /** Loaded meshes, by asset, kept while the manager lives */
    TMap<FAssetId, TSharedPtr<class MStaticMesh>> Meshes;

    /** Meshes whose data and images the loader is reading */
    TArray<FAssetId> PendingMeshes;

    /** Meshes that failed to load, so they are not requested again */
    TSet<FAssetId> FailedMeshes;

    /** Loaded materials, by asset, kept while the manager lives */
    TMap<FAssetId, FLoadedMaterial> Materials;

    /** How many loaded meshes and materials were replaced by a new reading */
    uint32 Reloads = 0;
};
