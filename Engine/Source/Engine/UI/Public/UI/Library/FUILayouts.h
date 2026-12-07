#pragma once

#include "CoreMinimal.h"
#include "UI/Data/FUILayout.h"

// Reads and writes layout files, knows the preset layouts, and answers questions about a layout's tree
class FUILayouts final
{
public: // Functions
    FUILayouts() = delete;

    /** Reads a layout file. FileName is used in error messages */
    [[nodiscard]] static TResult<FUILayout> Parse(FStringView Text, FStringView FileName);

    /** Layout as TOML, in a fixed order */
    [[nodiscard]] static FString ToToml(const FUILayout& Layout);

    /** The layout Name: a preset, or else the file Name.toml in Directory. Directory may be empty */
    [[nodiscard]] static TResult<FUILayout> Find(FStringView Name, FStringView Directory);

    /** Writes Layout to Layout.Name.toml in Directory, creating the directory when missing */
    [[nodiscard]] static TResult<void> Save(const FUILayout& Layout, FStringView Directory);

    /** The names of the presets in menu order, then of the layouts saved in Directory, sorted */
    [[nodiscard]] static TArray<FString> GetNames(FStringView Directory);

    /** True when Name is a preset's name, compared without regard to case */
    [[nodiscard]] static bool IsPreset(FStringView Name);

    /** Fails with a message when Name cannot name a saved layout: empty, a preset's name, or with a character other
        than letters, digits, spaces, '-' and '_' */
    [[nodiscard]] static TResult<void> CheckName(FStringView Name);

    /** Layout's node with Id, or null */
    [[nodiscard]] static const FUILayoutNode* FindNode(const FUILayout& Layout, int32 Id);

    /** True when Layout's node Id or a node below it is the central area */
    [[nodiscard]] static bool ContainsCentral(const FUILayout& Layout, int32 Id);

    /** The name of Dock as written in files, such as "RightTop" */
    [[nodiscard]] static FStringView GetDockName(EUIDock Dock);

    /** The dock with the name Name, compared without regard to case. Empty for an unknown name */
    [[nodiscard]] static TOptional<EUIDock> FindDock(FStringView Name);

private: // Functions
    /** The names of the presets, in menu order */
    [[nodiscard]] static TArrayView<const FStringView> GetPresetNames();

    /** The text of the preset Name, or empty */
    [[nodiscard]] static FStringView GetPresetText(FStringView Name);

    /** The path of the file of the saved layout Name in Directory */
    [[nodiscard]] static FString GetFilePath(FStringView Name, FStringView Directory);
};
