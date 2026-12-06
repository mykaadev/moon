#pragma once

#include "Assets/FAssetId.h"
#include "Assets/Library/FAssetTypes.h"
#include "CoreMinimal.h"
#include "Flipbooks/Data/FFlipbook.h"
#include "Jobs/JobsTypes.h"

// Loads the assets of the project by id. Each texture, font or sound is loaded once: loading it
// again returns the same object while anything still holds it. The CPU data of meshes and
// height maps comes from its loader
//
//     TResult<TSharedPtr<MTexture>> Ship = Application.GetAssets().LoadTexture(ShipId);
//     if (Ship.IsError()) { FLog::Error(LogGame, "{}", Ship.GetError().Message); }
class MAssetManager final
{
public: // Functions
    /** Releases the registry and the cache */
    ~MAssetManager();

    MAssetManager(const MAssetManager&) = delete;
    MAssetManager& operator=(const MAssetManager&) = delete;

    /** The texture of the image asset Id, loaded now if it is not loaded yet */
    [[nodiscard]] TResult<TSharedPtr<class MTexture>> LoadTexture(FAssetId Id);

    /** Starts loading the texture Id on a worker, unless it is loaded, loading or failed. FindTexture has it a few frames later */
    void RequestTexture(FAssetId Id);

    /** The texture Id when it is loaded, else null */
    [[nodiscard]] TSharedPtr<class MTexture> FindTexture(FAssetId Id) const;

    /** Turns the images that workers decoded into textures. The application calls it once per frame, on the main thread */
    void Update();

    /** The content files that changed outside the program, as Update found them in this frame: textures reload in place, and sounds load fresh at their next load */
    [[nodiscard]] const TArray<struct FFileChange>& GetChangedFiles() const { return ChangedFiles; }

    /** The mesh of the asset Id, read now if it is not loaded yet */
    [[nodiscard]] TResult<TSharedPtr<class MStaticMesh>> LoadMesh(FAssetId Id);

    /** Starts reading the mesh Id on a worker, unless it is loaded, loading or failed. FindMesh has it a few frames later */
    void RequestMesh(FAssetId Id);

    /** The mesh Id when it is loaded, else null */
    [[nodiscard]] TSharedPtr<class MStaticMesh> FindMesh(FAssetId Id) const;

    /** How many loaded meshes were replaced by a new reading of their changed files, so whoever keeps meshes knows to find them again */
    [[nodiscard]] uint32 GetMeshReloads() const { return MeshReloads; }

    /** True while a worker is still reading a texture or a mesh */
    [[nodiscard]] bool IsLoading() const;

    /** The CPU data of meshes and height maps, shared by drawing, physics and tools */
    [[nodiscard]] class MAssetLoader& GetLoader() { return *Loader; }

    /** The sound asset Id, a .wav file */
    [[nodiscard]] TResult<TSharedPtr<class MSound>> LoadSound(FAssetId Id);

    /** The flipbook Id, read once and kept until its file changes; null, after logging why, when it cannot be read */
    [[nodiscard]] const struct FFlipbook* FindFlipbook(FAssetId Id);

    /** The text of the asset Id's file, read now, after checking that it is of the type Expected, such as a .widget file */
    [[nodiscard]] TResult<FString> LoadText(FAssetId Id, EAssetType Expected) const;

    /** Reads the .input asset Id: its contexts, actions and bindings. Fails when it is missing, is not an .input file, or does not parse */
    [[nodiscard]] TResult<struct FInputActionSet> LoadInputActions(FAssetId Id) const;

    /** The index of every asset of the project */
    [[nodiscard]] const class MAssetRegistry& GetRegistry() const { return *Registry; }

    /** Finds the assets added since the start, such as a level that a tool saved: reads the content folder's .meta files again */
    TResult<void> RescanContent();

private:
    // The application creates the asset manager after the renderer and destroys it before
    friend class MApplication;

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

    /** Turns the meshes whose data and images are read into meshes */
    void FinishMeshes();

    /** The file name of the asset Id, such as "Rover.glb", which names its GPU objects; its id when it has no file */
    [[nodiscard]] FString GetDisplayName(FAssetId Id) const;

    /** Starts decoding each image asset that Data's materials name and that is not loaded, loading or failed; the ones still to come */
    TArray<FAssetId> RequestMeshTextures(const struct FMeshData& Data);

    /** The image asset Id as a mesh's materials read it, display-encoded with bSrgb, when it is loaded, else null */
    [[nodiscard]] TSharedPtr<class MTexture> FindMeshTexture(FAssetId Id, bool bSrgb) const;

    /** Decodes the texture Id from its file on a worker, for Use; with bReload, the texture that is loaded takes the new image */
    void StartDecode(FAssetId Id, FStringView Path, ETextureUse Use, bool bReload);

    /** Reloads or forgets the assets whose files changed */
    void ApplyChanges();

    /** Scans ContentDirectory for assets; textures are decoded on InJobs's workers */
    [[nodiscard]] static TResult<TUniquePtr<MAssetManager>> Create(FStringView ContentDirectory, class MRenderer& InRenderer, class MJobSystem& InJobs);

    /** Constructor */
    MAssetManager(TUniquePtr<class MAssetRegistry> InRegistry, class MRenderer& InRenderer, class MJobSystem& InJobs);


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
    TUniquePtr<class MAssetRegistry> Registry;

    /** Reads and shares the CPU data of meshes and height maps */
    TUniquePtr<class MAssetLoader> Loader;

    /** Loaded textures, by asset */
    TMap<FAssetId, TWeakPtr<class MTexture>> Textures;

    /** Image assets that meshes' materials name, with their smaller sizes, as display-encoded color and as linear values, kept while the manager lives */
    TMap<FAssetId, TSharedPtr<class MTexture>> ColorMeshTextures;
    TMap<FAssetId, TSharedPtr<class MTexture>> LinearMeshTextures;

    /** Loaded meshes, by asset, kept while the manager lives */
    TMap<FAssetId, TSharedPtr<class MStaticMesh>> Meshes;

    /** Meshes whose data and images the loader is reading */
    TArray<FAssetId> PendingMeshes;

    /** Meshes that failed to load, so they are not requested again */
    TSet<FAssetId> FailedMeshes;

    /** Loaded sounds, by asset */
    TMap<FAssetId, TWeakPtr<class MSound>> Sounds;

    /** Read flipbooks, by asset; unset for one that cannot be read, so it is not read again each frame */
    TMap<FAssetId, TOptional<struct FFlipbook>> Flipbooks;

    /** Watches the content folder, outside Shipping builds; null when it cannot */
    TUniquePtr<class MFileWatcher> Watcher;

    /** The files that changed in this frame */
    TArray<struct FFileChange> ChangedFiles;

    /** How many loaded meshes were replaced by a new reading */
    uint32 MeshReloads = 0;
};
