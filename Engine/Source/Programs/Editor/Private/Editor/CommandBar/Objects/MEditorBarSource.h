#pragma once

#include "Application/CommandBar/Objects/MCommandBarSource.h"
#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"

// The editor's rows in the command bar: assets, open and recent documents, Settings, panels and entities
class MEditorBarSource final : public MCommandBarSource
{
public: // Functions
    /** Rows for InEditor */
    explicit MEditorBarSource(class MEditor& InEditor);

    /** Puts an asset that was opened first in the recent ones, and keeps them for the next run */
    void NoteOpened(FAssetId Id);

    void Find(class FCommandBarSearch& Search) override;
    void FindEmpty(class FCommandBarSearch& Search) override;
    [[nodiscard]] TOptional<TResult<FString>> Run(const FCommandBarItem& Item) override;
    [[nodiscard]] bool Browse(const FCommandBarItem& Item) override;
    [[nodiscard]] FString GetScope(FStringView Sign) const override;

private:
    /** The row of an asset */
    [[nodiscard]] FCommandBarItem DescribeAsset(const struct FAssetEntry& Entry) const;

    /** Adds the assets */
    void AddAssets(class FCommandBarSearch& Search);

    /** Adds the settings and the sections of Settings */
    void AddSettings(class FCommandBarSearch& Search);

    /** Adds the panels that the Window menu lists */
    void AddPanels(class FCommandBarSearch& Search);

    /** Adds the entities of the shown world */
    void AddEntities(class FCommandBarSearch& Search);

    /** Runs an editor command; its message, or its error */
    [[nodiscard]] TResult<FString> RunCommand(FStringView Id, const class FCommandArguments& Arguments);

    /** Selects an entity and moves the view to it */
    [[nodiscard]] TResult<FString> ShowEntity(FStringView Reference);

    /** Reads the recent assets from the user's file, once */
    void ReadRecent();

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The assets that were opened, newest first */
    TArray<FAssetId> Recent;

    /** True once Recent was read from the user's file */
    bool bRecentRead = false;

    /** The folder of the files with the recent assets */
    static constexpr FStringView RecentFolder = "RecentAssets";

    /** The most recent assets kept */
    static constexpr int32 MaxRecent = 8;
};

// The kinds of rows the editor adds
struct FEditorBarKinds final
{
    /** Id: the asset's id; opens it */
    static constexpr FName Asset = FName("Asset");

    /** Id: the setting's name; shows it in Settings */
    static constexpr FName Setting = FName("Setting");

    /** Id: the name of a section of Settings; shows it */
    static constexpr FName Section = FName("Section");

    /** Id: the panel's id; shows it */
    static constexpr FName Panel = FName("Panel");

    /** Id: the entity's reference; selects and frames it */
    static constexpr FName Entity = FName("Entity");
};
