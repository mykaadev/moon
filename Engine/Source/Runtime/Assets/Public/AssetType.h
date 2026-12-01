#pragma once

#include "CoreMinimal.h"

// The kinds of asset the engine can load
enum class EAssetType : uint8
{
    Texture, // An image: .png
    Font,    // A TrueType font: .ttf
    Data,    // Authored values: .toml
    InputActions, // Input contexts, actions and bindings: .input
    Scene,        // A scene: .scene, with its objects in the Objects folder beside it
    Prefab,       // A prefab, a hierarchy of entities to place many times: .prefab, with its objects in the Objects folder beside it
    Sound,        // A sound: .wav
};

// Names and file extensions of the asset types
class FAssetTypes final
{
public: // Functions
    FAssetTypes() = delete;

    /** The name of Type, as written in .meta files: "Texture", "Font", "Data", "InputActions", "Scene", "Prefab" or "Sound" */
    [[nodiscard]] static FStringView GetName(EAssetType Type);

    /** The type with the name Name, compared without regard to case. Empty for an unknown name */
    [[nodiscard]] static TOptional<EAssetType> FromName(FStringView Name);

    /** The type of a source file with the extension Extension (without the dot). Empty for files that are not assets */
    [[nodiscard]] static TOptional<EAssetType> FromFileExtension(FStringView Extension);
};
