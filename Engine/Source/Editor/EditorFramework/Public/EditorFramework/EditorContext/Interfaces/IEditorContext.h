#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/CoreMinimal.h"
#include "World/Types/FEntity.h"

// What editor tools see of the editor
class IEditorContext
{
public: // Functions
    /** Virtual, so the editor that implements it can be destroyed through it */
    virtual ~IEditorContext() = default;

    /** The application the editor runs in; valid from the editor's start to its shutdown */
    [[nodiscard]] virtual class MApplication& GetApplication() const = 0;

    /** The commands */
    [[nodiscard]] virtual MCommandRegistry& GetCommands() const = 0;

    /** Runs the command Id for a person; returns nothing after a failure */
    virtual TOptional<FCommandResult> RunCommand(FStringView Id, const FCommandArguments& Arguments = {}) = 0;

    /** True while the game plays or a prefab is simulated */
    [[nodiscard]] virtual bool IsPlaying() const = 0;

    /** The active document's undo history, for changes of its world; changes when another document becomes active */
    [[nodiscard]] virtual class MTransactions& GetTransactions() const = 0;

    /** The undo history of the tab in front, which Undo takes back: an asset's own, or the active document's */
    [[nodiscard]] virtual class MHistory& GetHistory() const = 0;

    /** The undo history for changes of the file of Asset: that of its tab, or the active document's while it has no tab */
    [[nodiscard]] virtual class MHistory& GetAssetHistory(FAssetId Asset) const = 0;

    /** Every undo history: those of the open documents, then those of the asset tabs; keep none across frames */
    [[nodiscard]] virtual TArray<class MHistory*> GetHistories() const = 0;

    /** The world the panels show: the play world while it runs, the active document's world otherwise */
    [[nodiscard]] virtual class MWorld& GetShownWorld() = 0;

    /** The primary selected entity, the one picked last, or an invalid handle when nothing is selected */
    [[nodiscard]] virtual FEntity GetSelection() const = 0;

    /** Every selected entity that still exists, the primary one last */
    [[nodiscard]] virtual TArray<FEntity> GetSelectedEntities() const = 0;

    /** True when Entity is selected */
    [[nodiscard]] virtual bool IsSelected(FEntity Entity) const = 0;

    /** Selects Entity alone, or nothing when invalid */
    virtual void Select(FEntity Entity) = 0;

    /** The mode that is on, one of MEditorModeRegistry; empty while the viewport only selects and moves */
    [[nodiscard]] virtual FName GetMode() const = 0;

    /** Turns the mode Id on, which opens its panel and ends the mode before it; empty selects again */
    virtual void SetMode(FName Id) = 0;

    /** The tool that has the left button in the viewport, such as a brush; empty while the button selects */
    [[nodiscard]] virtual FName GetViewTool() const = 0;

    /** Gives the left button in the viewport to the tool Id; empty selects again. The mode that is on stays */
    virtual void SetViewTool(FName Id) = 0;

    /** Has Drag follow the mouse until the left button goes up, as one step to undo that is called Title. Call it in the frame of the press */
    virtual void BeginDrag(FStringView Title, TUniquePtr<class MViewDrag> Drag) = 0;

    /** The asset selected in the Content Browser, the last of several; none while it has no selection */
    [[nodiscard]] virtual FAssetId GetBrowsedAsset() const = 0;

    /** What the authoring commands use, for tools that read references outside a command */
    [[nodiscard]] virtual const struct FAuthoringCommandContext& GetAuthoringContext() const = 0;

    /** What a property grid needs to show assets, pieces and lists, for windows that draw one */
    [[nodiscard]] virtual struct FPropertyGridContext MakeGridContext() = 0;

    /** The open documents, the scene first; keep none across frames */
    [[nodiscard]] virtual TArray<class MEditorDocument*> GetDocuments() const = 0;

    /** The index of the document that the panels show */
    [[nodiscard]] virtual int32 GetActiveDocument() const = 0;

    /** Shows the document Index in the panels and restores what was selected in it */
    virtual void ActivateDocument(int32 Index) = 0;
};
