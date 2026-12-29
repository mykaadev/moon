#pragma once

#include "Assets/Materials/Types/FMaterial.h"
#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "Core/Jobs/Types/JobsTypes.h"
#include "Rendering/MaterialGraphs/Types/MaterialGraphTypes.h"
#include "World/Subsystems/SSubsystem.h"

// Loads the project's textures, meshes and materials by id
class SRenderAssetsSubsystem final : public SSubsystem
{
public: // Functions
    /** Registers the manager with Types as a subsystem of the session, run before each frame draws */
    static void RegisterSubsystem(class MComponentRegistry& Types);

    /** Finds the session's renderer, jobs, asset registry and asset loader, which outlive it */
    void Initialize(class MSession& Session) override;

    /** Constructor */
    SRenderAssetsSubsystem();

    /** Waits for the decodes still running, and releases the cache */
    ~SRenderAssetsSubsystem() override;

    /** The texture of the image asset Id, loaded now if it is not loaded yet */
    [[nodiscard]] TResult<TSharedPtr<class ATextureAsset>> LoadTexture(FAssetId Id);

    /** Starts loading texture Id on a worker, unless loaded, loading or failed; one made in code is ready at once. True while it loads */
    bool RequestTexture(FAssetId Id);

    /** The texture Id when it is loaded, else null */
    [[nodiscard]] TSharedPtr<class ATextureAsset> FindTexture(FAssetId Id) const;

    /** The image asset Id as things in a 3D scene show it: with smaller sizes, so that it is calm far away. Starts loading it when it is
     * not loaded, and is null until then */
    [[nodiscard]] TSharedPtr<class ATextureAsset> TakeSceneTexture(FAssetId Id);

    /** Reloads changed assets and turns decoded images into textures */
    void OnFrame(float DeltaTime) override;

    /** Starts reading mesh Id on a worker, unless loaded, loading or failed; one made in code is ready at once */
    void RequestMesh(FAssetId Id);

    /** The mesh Id when it is loaded, else null */
    [[nodiscard]] TSharedPtr<class AStaticMeshAsset> FindMesh(FAssetId Id) const;

    /** The material Id, read once and kept; null after logging why when unreadable */
    [[nodiscard]] TSharedPtr<class AMaterialAsset> FindMaterial(FAssetId Id);

    /** The values of the material Id, as FindMaterial reads them; null when it cannot be read */
    [[nodiscard]] const FMaterial* FindMaterialValues(FAssetId Id);

    /** Draws material Id with Values until a file of a material changes, or for good when no file has that id */
    void ShowMaterial(FAssetId Id, const FMaterial& Values);

    /** Draws the materials that are made of the graph Id as Graph says until its file changes. A graph with problems changes nothing */
    void ShowGraph(FAssetId Id, const struct FMaterialGraph& Graph);

    /** The same for a graph that is written already */
    void ShowGraphCode(FAssetId Id, FMaterialCode Code);

    /** What the compiler says about the newest shader of the graph Id; empty while nothing is wrong */
    [[nodiscard]] FString GetGraphError(FAssetId Id) const;

    /** What the graph Id became, read when it is not yet; empty for one that cannot be drawn */
    [[nodiscard]] const FMaterialCode& GetGraphCode(FAssetId Id) { return TakeGraph(Id).Code; }

    /** How many loaded meshes and materials were replaced, so holders know to look again */
    [[nodiscard]] uint32 GetReloads() const { return Reloads; }

    /** Reads the mesh Id again, as when its cooked data was made; the old one draws until the new one is ready */
    void ReloadMesh(FAssetId Id);

    /** Another scene opens: once it has loaded, frees the meshes, materials and textures that nobody holds or asked for since. Each loads again when it is asked for */
    void ReleaseUnused();

    /** True while a worker is still reading a texture or a mesh */
    [[nodiscard]] bool IsLoading() const override;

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

        /** The same, whose alpha says where the surface has holes */
        MeshCutOut,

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
        TSharedPtr<class AMaterialAsset> Material;

        /** Why it cannot be read, so the log says it once */
        FString Error;

        /** True while an image it names is still being read, or the shader of its graph is still made */
        bool bWaiting = false;

        /** False for one made in code, such as for a preview, which no change of a file touches */
        bool bHasFile = true;

        /** True while it shows values that its file does not have */
        bool bTried = false;
    };

    /** A material graph as it was read */
    struct FLoadedGraph final
    {
        /** What it became */
        FMaterialCode Code;

        /** The shader of that; null for a graph that cannot be drawn */
        TSharedPtr<class MMaterialShader> Shader;

        /** True while it shows a graph that its file does not have */
        bool bTried = false;
    };

    /** All that images become for materials, and all that they become */
    static constexpr ETextureUse MeshUses[] = {ETextureUse::MeshColor, ETextureUse::MeshCutOut, ETextureUse::MeshLinear};
    static constexpr ETextureUse AllUses[] = {
        ETextureUse::Sprite, ETextureUse::MeshColor, ETextureUse::MeshCutOut, ETextureUse::MeshLinear};

private: // Functions
    /** Makes the image Id the texture for Use when it was made in code; false for the image of a file */
    bool TakeCodeImage(FAssetId Id, ETextureUse Use);

    /** Shows what changed in the images made in code */
    void ShowImageChanges();

    /** Turns the images that workers decoded into textures: with bAll every one, else those the next frame has room for */
    void FinishTextures(bool bAll);

    /** Keeps Texture, decoded for Pending */
    void KeepTexture(const FPendingTexture& Pending, TUniquePtr<class ATextureAsset> Texture);

    /** Turns the meshes whose data and images are read into meshes, while the next frame has room for them */
    void FinishMeshes();

    /** Turns the mesh Id into one that draws, or notes that it failed; false while its data or images are missing */
    [[nodiscard]] bool FinishMesh(FAssetId Id);

    /** A mesh of the asset Id from Data and its embedded Images */
    [[nodiscard]] TResult<TUniquePtr<class AStaticMeshAsset>> MakeMesh(
        FAssetId Id, const struct FMeshData& Data, TArrayView<const struct FImage> Images) const;

    /** The file name of the asset Id, such as "Rover.glb"; its id when it has no file */
    [[nodiscard]] FString GetDebugName(FAssetId Id) const;

    /** Starts decoding the image assets that Surfaces name; returns those still to come */
    TArray<FAssetId> RequestImages(TArrayView<const struct FMeshMaterial> Surfaces);

    /** Starts decoding the image asset Id for a material that reads Read from it, unless it is there; adds it to Waiting while it is to come */
    void RequestImage(FAssetId Id, EMaterialImage Read, TArray<FAssetId>& Waiting);

    /** The graph Id, read when it is not yet; the log says what is wrong with it */
    [[nodiscard]] const FLoadedGraph& TakeGraph(FAssetId Id);

    /** Reads the graph Id again, and shows it in the materials that are made of it */
    void ReloadGraph(FAssetId Id);

    /** Shows what the graph Id became in the materials that are made of it */
    void PlaceGraph(FAssetId Id);

    /** True when the graph of Values shows the image Id */
    [[nodiscard]] bool ShowsInGraph(const FMaterial& Values, FAssetId Id) const;

    /** What an image becomes for a material that reads Read from it */
    [[nodiscard]] static ETextureUse GetUse(EMaterialImage Read);

    /** The image asset Id as a mesh's materials read it; null when not loaded */
    [[nodiscard]] TSharedPtr<class ATextureAsset> FindMeshTexture(FAssetId Id, EMaterialImage Read) const;

    /** Sets how OutImage draws to what the asset File says */
    static void ReadSettings(const FString& File, struct FImage& OutImage);

    /** Decodes texture Id from its file on a worker; bReload swaps in the new image */
    void StartDecode(FAssetId Id, FStringView Path, ETextureUse Use, bool bReload);

    /** Frees what the scene that opened does not use, once nothing has loaded for a while */
    void FreeUnused(float DeltaTime);

    /** Reloads the textures, meshes and materials whose files changed */
    void ApplyChanges();

    /** Reads every loaded material again and replaces those that differ */
    void ReloadMaterials();

    /** Makes Loaded the material Read holds; true when it is another one now */
    bool SetMaterial(FLoadedMaterial& Loaded, const TResult<FMaterial>& Read);

    /** Puts the values of Loaded in GPU memory once their images are there; true when it shows them */
    bool PlaceMaterial(FLoadedMaterial& Loaded);

    /** Notes why Loaded cannot be drawn; true when it was drawn until now */
    static bool FailMaterial(FLoadedMaterial& Loaded, FStringView Error);

    /** Reads the image Id again for the materials that show it, those that meshes made in code bring along too */
    void ReloadMaterialImage(FAssetId Id);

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
    TMap<FAssetId, TWeakPtr<class ATextureAsset>> Textures;

    /** Textures loaded by request and images that meshes name, kept while the scene uses them */
    TMap<FTextureKey, TSharedPtr<class ATextureAsset>> KeptTextures;

    /** Textures being decoded */
    TArray<FPendingTexture> PendingTextures;

    /** Textures that failed to load, so they are not requested again */
    TSet<FAssetId> FailedTextures;

    /** Loaded meshes, by asset, kept while the scene uses them */
    TMap<FAssetId, TSharedPtr<class AStaticMeshAsset>> Meshes;

    /** Meshes whose data and images the loader is reading */
    TArray<FAssetId> PendingMeshes;

    /** Meshes that failed to load, so they are not requested again */
    TSet<FAssetId> FailedMeshes;

    /** Loaded materials, by asset, kept while the scene uses them */
    TMap<FAssetId, FLoadedMaterial> Materials;

    /** The graphs that the loaded materials are made of */
    TMap<FAssetId, FLoadedGraph> Graphs;

    /** Makes the shaders of the graphs */
    TUniquePtr<class MMaterialShaders> Shaders;

    /** How many loaded meshes and materials were replaced by a new reading */
    uint32 Reloads = 0;

    /** What was loaded when the scene opened and nobody asked for since; empty once the unused ones are freed. Asking is no change for those who ask */
    mutable TSet<FAssetId> Unasked;

    /** For how many seconds nothing has loaded since the scene opened */
    float QuietSeconds = 0.0f;
};
