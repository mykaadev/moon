#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "Strings/FName.h"
#include "Style/StyleNames.h"

// The kinds of asset the engine can load
enum class EAssetType : uint8
{
    Texture, // An image: .png
    Font,    // A TrueType font: .ttf
    Data,    // Authored values: .toml
    InputActions, // Input contexts, actions and bindings: .input
    Scene,        // A scene: .scene, with its objects in the Objects folder beside it
    Prefab, // A hierarchy of entities to place many times: .prefab, with its objects in the Objects folder beside it
    Sound, // A sound: .wav or .ogg
    Widget, // A screen of game UI, a tree of anchored widgets: .widget
    Style, // Named looks that widgets use: fonts and colors: .style
    Flipbook, // Frames of a sprite sheet shown one after another: .flipbook
    Mesh, // A 3D model with its materials: .gltf or .glb
};

// One asset that the registry knows
struct FAssetEntry final
{
    /** The identity of the asset */
    FAssetId Id;

    /** The kind of asset */
    EAssetType Type = EAssetType::Data;

    /** The source file, such as Content/Sprites/Ship.png */
    FString SourcePath;
};

// One kind of asset, which the module that owns it registers in MAssetKinds
//
//     Registries.Get<MAssetKinds>().Register({.Name = FAudioAssetKinds::Sound, .Extensions = {"wav", "ogg"},
//         .Icon = EUIIcon::Music, .Hue = EUIHue::Violet, .Order = 4});
struct FAssetKindDesc final
{
public: // Functions
    /** The name people see, such as "Input" */
    [[nodiscard]] FStringView GetLabel() const { return Label.IsEmpty() ? Name.GetText() : Label; }

    /** The word in messages, such as "input actions" or "texture" */
    [[nodiscard]] FString GetNoun() const { return Noun.IsEmpty() ? FString(Name.GetText()).ToLower() : FString(Noun); }

public: // Variables
    /** The name written in .meta files, such as "Texture"; compared without regard to case */
    FName Name{};

    /** The extensions of its source files, without the dot, such as "wav" and "ogg" */
    TArray<FStringView> Extensions{};

    /** The name people see, such as "Input"; the name when empty */
    FStringView Label{};

    /** The word in messages, such as "input actions"; the name in lowercase when empty */
    FStringView Noun{};

    /** Whether an asset in a folder of its own name is shown and found as that folder, such as a scene */
    bool bFolderAsset = false;

    /** The icon of the kind in the editor */
    EUIIcon Icon = EUIIcon::None;

    /** The color of the kind in the editor */
    EUIHue Hue = EUIHue::Gray;

    /** Where the kind sits in lists of kinds, lower first */
    int32 Order = 0;
};
