#pragma once

#include "AssetId.h"
#include "AssetType.h"
#include "CoreMinimal.h"
#include "DataAsset.h"

// Loads the assets of the project by id. Each texture, font or sound is loaded once: loading it
// again returns the same object while anything still holds it
//
//     TResult<TSharedPtr<MTexture>> Ship = Application.GetAssets().LoadTexture(ShipId);
//     if (Ship.IsError()) { FLog::Error(LogGame, "{}", Ship.GetError().Message); }
//
// Owner of:   the asset registry, the cache of loaded textures, fonts and sounds
// Writes:     LoadTexture, LoadFont, LoadSound
// Reads:      LoadData, GetRegistry
// Events:     none
// Uses:       Assets, the renderer to create textures and fonts
// Saved:      nothing
class MAssetManager final
{
public: // Functions
    /** Releases the registry and the cache */
    ~MAssetManager();

    MAssetManager(const MAssetManager&) = delete;
    MAssetManager& operator=(const MAssetManager&) = delete;

    /** The texture of the image asset Id */
    [[nodiscard]] TResult<TSharedPtr<class MTexture>> LoadTexture(FAssetId Id);

    /** The font asset Id, rendered at PixelHeight */
    [[nodiscard]] TResult<TSharedPtr<class MFont>> LoadFont(FAssetId Id, float PixelHeight);

    /** The sound asset Id, a .wav file */
    [[nodiscard]] TResult<TSharedPtr<class MSound>> LoadSound(FAssetId Id);

    /** The values of the data asset Id, read from its file on each call */
    [[nodiscard]] TResult<FDataAsset> LoadData(FAssetId Id) const;

    /** Reads the .input asset Id: its contexts, actions and bindings. Fails when it is missing, is not an .input file, or does not parse */
    [[nodiscard]] TResult<struct FInputActionSet> LoadInputActions(FAssetId Id) const;

    /** The index of every asset of the project */
    [[nodiscard]] const class MAssetRegistry& GetRegistry() const { return *Registry; }

    /** Finds the assets added since the start, such as a level that a tool saved: reads the content folder's .meta files again */
    TResult<void> RescanContent();

private:
    // The application creates the asset manager after the renderer and destroys it before
    friend class MApplication;

    /** A font asset at one pixel height */
    struct FFontKey final
    {
        /** The font asset */
        FAssetId Id;

        /** The height the font is rendered at, in pixels */
        float PixelHeight = 0.0f;

        /** A hash of the key, for hashed containers */
        [[nodiscard]] uint64 GetTypeHash() const { return HashCombine(Id.GetTypeHash(), static_cast<uint64>(PixelHeight * 64.0f)); }

        /** True when both keys are the same */
        [[nodiscard]] bool operator==(const FFontKey& Other) const = default;
    };

    /** Scans ContentDirectory for assets */
    [[nodiscard]] static TResult<TUniquePtr<MAssetManager>> Create(FStringView ContentDirectory, class MRenderer& InRenderer);

    /** Constructor */
    MAssetManager(TUniquePtr<class MAssetRegistry> InRegistry, class MRenderer& InRenderer);

    /** The source file of the asset Id, after checking that the asset exists and is of the type Expected */
    [[nodiscard]] TResult<FString> FindSourcePath(FAssetId Id, EAssetType Expected) const;

private: // Variables
    /** Creates the textures and fonts */
    class MRenderer& Renderer;

    /** The index of every asset of the project */
    TUniquePtr<class MAssetRegistry> Registry;

    /** Loaded textures, by asset */
    TMap<FAssetId, TWeakPtr<class MTexture>> Textures;

    /** Loaded fonts, by asset and pixel height */
    TMap<FFontKey, TWeakPtr<class MFont>> Fonts;

    /** Loaded sounds, by asset */
    TMap<FAssetId, TWeakPtr<class MSound>> Sounds;
};
