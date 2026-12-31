#pragma once

#include "Assets/Types/FAssetId.h"
#include "Assets/Types/FAssetTable.h"
#include "Core/CoreMinimal.h"
#include "Core/Strings/Types/FName.h"
#include "Core/Style/Types/FUIIcon.h"

// One asset that the registry knows
struct FAssetEntry final
{
    /** The identity of the asset */
    FAssetId Id;

    /** The type of asset, the name of its registered type, such as "Texture" */
    FName Type;

    /** The asset file, such as Content/Sprites/Ship.asset; for a row of a table Content/Items.asset/Iron.asset, as LAssetTablesLibrary tells */
    FString File;

    /** The module whose Content folder holds it, such as "Blockout"; empty for the project's own */
    FString Module;
};

// One type of asset, registered in MAssetTypeRegistry by the module that owns it
struct FAssetTypeDesc final
{
public: // Functions
    /** The name people see, such as "Input" */
    [[nodiscard]] FStringView GetLabel() const { return Label.IsEmpty() ? Name.GetText() : Label; }

    /** The word in messages, such as "input actions" or "texture" */
    [[nodiscard]] FString GetNoun() const { return Noun.IsEmpty() ? FString(Name.GetText()).ToLower() : FString(Noun); }

public: // Variables
    /** The name written in asset files, such as "Texture"; compared without regard to case */
    FName Name;

    /** The type that it is a kind of, such as Flow for a dialogue: its assets go wherever those go. Empty for none */
    FName Base;

    /** The extensions of the files it imports, without the dot, such as "wav" and "ogg"; none for one made only here */
    TArray<FStringView> Extensions;

    /** The name people see, such as "Input"; the name when empty */
    FStringView Label;

    /** The word in messages, such as "input actions"; the name in lowercase when empty */
    FStringView Noun;

    /** Whether its file is TOML that can name other assets by id */
    bool bTextReferences = false;

    /** Whether its assets can be rows of a table. Only for one whose code reads files with LAssetFileLibrary or MAssetRegistry::LoadText */
    bool bInTables = false;

    /** The icon of the type in the editor */
    FUIIcon Icon = EUIIcon::None;

    /** The color of the type in the editor */
    EUIHue Hue = EUIHue::Gray;

    /** The tone of the type's tag in the editor */
    EUITone Tone = EUITone::Muted;

    /** A line about an asset of the type for people, such as "a 3D model"; empty for none */
    FStringView Summary;

    /** Where the type sits in lists of types, lower first */
    int32 Order = 0;

    /** The text of a new asset of the type; unset when the editor cannot make one */
    TOptional<FStringView> NewText;

    /** The struct whose values its files hold, in one table named after it. Null for a type with files of another form */
    const FStructInfo* Struct = nullptr;

    /** The tables of Root, the text of the asset file File, that can hold words for players. Null when only registered structs do */
    TFunction<TResult<TArray<FAssetTable>>(const FTomlNode& Root, FStringView File)> GetTables{};

    /** The types that other modules add for the tables, whose defaults in C++ can hold words for players. Null for none */
    TFunction<TArray<const FStructInfo*>()> GetTableTypes{};

    /** The file in Directory that Cook makes of the asset Entry. Null when nothing is made of an asset of the type */
    TFunction<TResult<FString>(const class MAssetRegistry& Assets, const FAssetEntry& Entry, FStringView Directory)> GetCookedFile{};

    /** Makes that file, which a shared game needs because it cannot make it itself. Runs on any thread, and can take seconds */
    TFunction<TResult<void>(const class MAssetRegistry& Assets, const FAssetEntry& Entry, FStringView Directory)> Cook{};
};
