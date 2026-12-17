#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "Strings/FName.h"
#include "Style/StyleNames.h"

// One asset that the registry knows
struct FAssetEntry final
{
    /** The identity of the asset */
    FAssetId Id;

    /** The type of asset, the name of its registered type, such as "Texture" */
    FName Type;

    /** The source file, such as Content/Sprites/Ship.png */
    FString SourcePath;

    /** The module whose Content folder holds it, such as "Blockout"; empty for the project's own */
    FString Module;
};

// One type of asset, which the module that owns it registers in MAssetTypes
//
//     FAssetTypeDesc Desc;
//     Desc.Name = FAudioAssetTypes::Sound;
//     Desc.Extensions = {"wav", "ogg"};
//     Desc.Icon = EUIIcon::Music;
//     Desc.Hue = EUIHue::Violet;
//     Desc.Order = 4;
//     AssetTypes.Register(Desc);
struct FAssetTypeDesc final
{
public: // Functions
    /** The name people see, such as "Input" */
    [[nodiscard]] FStringView GetLabel() const { return Label.IsEmpty() ? Name.GetText() : Label; }

    /** The word in messages, such as "input actions" or "texture" */
    [[nodiscard]] FString GetNoun() const { return Noun.IsEmpty() ? FString(Name.GetText()).ToLower() : FString(Noun); }

public: // Variables
    /** The name written in .meta files, such as "Texture"; compared without regard to case */
    FName Name;

    /** The extensions of its source files, without the dot, such as "wav" and "ogg" */
    TArray<FStringView> Extensions;

    /** The name people see, such as "Input"; the name when empty */
    FStringView Label;

    /** The word in messages, such as "input actions"; the name in lowercase when empty */
    FStringView Noun;

    /** Whether an asset in a folder of its own name is shown and found as that folder, such as a scene */
    bool bFolderAsset = false;

    /** Whether its source file is TOML text that may name other assets by id, such as authored values; set for each type
     *  that MAssetRegistry::LoadText reads */
    bool bTextReferences = false;

    /** The icon of the type in the editor */
    EUIIcon Icon = EUIIcon::None;

    /** The color of the type in the editor */
    EUIHue Hue = EUIHue::Gray;

    /** The tone of the type's tag in the editor */
    EUITone Tone = EUITone::Muted;

    /** A line about an asset of the type for people, such as "a 3D model"; empty for none */
    FStringView Summary;

    /** Where the type sits in lists of types, lower first */
    int32 Order = 0;
};
