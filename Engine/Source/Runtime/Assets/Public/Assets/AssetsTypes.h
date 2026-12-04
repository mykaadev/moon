#pragma once

#include "Assets/FAssetId.h"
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
    Sound,        // A sound: .wav or .ogg
    Widget,       // A screen of game UI, a tree of anchored widgets: .widget
    Style,        // Named looks that widgets use: fonts and colors: .style
    Flipbook,     // Frames of a sprite sheet shown one after another: .flipbook
    Mesh,         // A 3D model with its materials: .gltf or .glb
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
