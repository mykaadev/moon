#pragma once

#include "Core/CoreMinimal.h"
#include "UI/Types/FUILayout.h"

// Reads and writes layout files and knows the preset layouts
class LUILayoutsLibrary final
{
public: // Functions
    LUILayoutsLibrary() = delete;

    /** Reads a layout file. FileName is used in error messages */
    [[nodiscard]] static TResult<FUILayout> Parse(FStringView Text, FStringView FileName);

    /** Layout as TOML, in a fixed order */
    [[nodiscard]] static FString ToToml(const FUILayout& Layout);

    /** Reads the layout file at Path */
    [[nodiscard]] static TResult<FUILayout> ReadFile(FStringView Path);

    /** Writes Layout to the file at Path, creating its folder when missing */
    [[nodiscard]] static TResult<void> WriteFile(const FUILayout& Layout, FStringView Path);

    /** The path of the file of the saved layout Name in Directory */
    [[nodiscard]] static FString GetFilePath(FStringView Name, FStringView Directory);

    /** The layout Name: a preset, or else the file Name.ini in Directory. Directory may be empty */
    [[nodiscard]] static TResult<FUILayout> FindLayout(FStringView Name, FStringView Directory);

    /** Writes Layout to Layout.Name.ini in Directory, creating the directory when missing */
    [[nodiscard]] static TResult<void> Save(const FUILayout& Layout, FStringView Directory);

    /** The names of the presets in menu order, then of the layouts saved in Directory, sorted */
    [[nodiscard]] static TArray<FString> GetNames(FStringView Directory);

    /** True when Name is a preset's name, compared without regard to case */
    [[nodiscard]] static bool IsPreset(FStringView Name);

    /** Fails with a message when Name cannot name a saved layout */
    [[nodiscard]] static TResult<void> CheckName(FStringView Name);

    /** Layout's node with Id, or null */
    [[nodiscard]] static const FUILayoutNode* FindNode(const FUILayout& Layout, int32 Id);

    /** True when Layout's node Id or a node below it is the central area */
    [[nodiscard]] static bool ContainsCentral(const FUILayout& Layout, int32 Id);

    /** The name of Dock as written in files, such as "RightTop" */
    [[nodiscard]] static FStringView GetDockName(EUIDock Dock);

    /** The dock with the name Name, compared without regard to case. Empty for an unknown name */
    [[nodiscard]] static TOptional<EUIDock> FindDock(FStringView Name);

    /** What Layout shows, without sizes: the splits, the tabs, the floating panels and the open panels */
    [[nodiscard]] static FString GetShape(const FUILayout& Layout);

    /** Every panel id that Layout names, sorted and once each */
    [[nodiscard]] static TArray<FString> GetPanelIds(const FUILayout& Layout);

private: // Types
    // A layout compiled into the program
    struct FPreset final
    {
        /** The name shown in menus */
        FString Name;

        /** Where the menu lists it, lowest first */
        int64 Order = 0;

        /** The layout file's text */
        FStringView Text;
    };

    // A preset file embedded while building
    struct FPresetFile final
    {
        /** The file's path from its module's folder, for error messages */
        FStringView Path;

        /** The file's text */
        FStringView Text;
    };

private: // Functions
    /** Every preset file in the Config/Layouts folder of the program and of the modules it links */
    [[nodiscard]] static TArrayView<const FPresetFile> GetPresetFiles();

    /** The presets, in menu order */
    [[nodiscard]] static TArrayView<const FPreset> GetPresets();

    /** The preset Name, compared without regard to case, or null */
    [[nodiscard]] static const FPreset* FindPreset(FStringView Name);

    /** One [[Node]] table. FileName is used in error messages */
    [[nodiscard]] static TResult<FUILayoutNode> ReadNode(const class FTomlNode& Table, FStringView FileName);

    /** One [[Floating]] table. FileName is used in error messages */
    [[nodiscard]] static TResult<FUILayoutFloating> ReadFloating(const class FTomlNode& Table, FStringView FileName);

    /** An error when a split of Layout names a child that does not exist */
    [[nodiscard]] static TResult<void> CheckChildren(const FUILayout& Layout, FStringView FileName);

    /** Value rounded to three decimals and written, so files stay short and stable */
    [[nodiscard]] static FString FormatNumber(double Value);

    /** One [[Node]] table as text */
    [[nodiscard]] static FString WriteNode(const FUILayoutNode& Node);
};
