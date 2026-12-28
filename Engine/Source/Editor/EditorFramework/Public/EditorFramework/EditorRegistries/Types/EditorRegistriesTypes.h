#pragma once

#include "Assets/Types/FAssetId.h"
#include "Authoring/Transactions/Types/TransactionsTypes.h"
#include "Core/CoreMinimal.h"
#include "Core/Reflection/Objects/MStructObject.h"
#include "Core/Strings/Types/FName.h"
#include "Core/Style/Types/FUIIcon.h"
#include "EditorFramework/AssetEditors/Objects/MAssetEditor.h"
#include "EditorFramework/EditorRegistries/Types/FPlacedEntity.h"

// What an editor module tells the editor about one asset type it owns
struct FAssetEditorDesc final
{
    /** The asset type, as its runtime module registered it */
    FName Type;

    /** Makes what shows and changes the asset Asset in its tab in the editor Editor. Null for what the editor has for all assets like it, such as graphs */
    TFunction<TUniquePtr<class MAssetEditor>(class IEditorContext& Editor, FAssetId Asset)> Create{};

    /** What the asset Entry puts into a scene; unset when it cannot be read. Null for a type that no scene takes */
    TFunction<TOptional<FPlacedEntity>(class IEditorContext& Editor, const struct FAssetEntry& Entry)> GetPlaced{};

    /** Changes the picture of the asset Entry in lists, which has its icon already; may be null */
    TFunction<void(class IEditorContext& Editor, const FAssetEntry& Entry, struct FAssetThumbnailView& View)> Describe{};

    /** One line about the asset Entry, such as its size, for when it is selected in the Content Browser. Null for the summary of its type */
    TFunction<FString(class IEditorContext& Editor, const FAssetEntry& Entry)> GetSummary{};
};

// The values of one asset, read so that they can change together with those of other assets
struct FAssetValues final
{
    /** What the values are, which heads them, such as "Material" */
    FString Name;

    /** The values */
    MStructObject Values;

    /** What a reset gives back, an object of the same struct; empty for the struct's defaults */
    MStructObject Base;
};

// How the values of an asset type are read and written, so that Shared Properties can edit many assets at once
struct FAssetValuesDesc final
{
    /** The asset type, as its runtime module registered it */
    FName Type;

    /** Reads the values of the asset Entry from its file */
    TFunction<TResult<FAssetValues>(class IEditorContext& Editor, const struct FAssetEntry& Entry)> Read{};

    /** The change of Entry's file that gives it Values, or why it cannot have them; writes nothing */
    TFunction<TResult<FFileEdit>(class IEditorContext& Editor, const struct FAssetEntry& Entry, const FAssetValues& Values)> MakeEdit{};

    /** Shows Values, which the file may not have yet, such as while a value is dragged; may be null */
    TFunction<void(class IEditorContext& Editor, FAssetId Asset, const FAssetValues& Values)> Show{};

    /**
     * Called once after the files of Assets, all of this type, were written with Values, in the same order; may be null.
     * Read no file here that Values can stand for: the first read of a file just written is slow on Windows
     */
    TFunction<void(class IEditorContext& Editor, const TArray<FAssetId>& Assets, const TArray<const FAssetValues*>& Values)> OnSaved{};
};

// The list behind an Options(...) marker, such as the pieces of a texture
struct FPropertyOptionsDesc final
{
    /** The name that Options(...) markers use */
    FName Name;

    /** The texts that a person picks from for the field Row; unset for a field to type in */
    TFunction<TOptional<TArray<FString>>(class IEditorContext& Editor, const struct FPropertyRowView& Row)> GetChoices{};
};

// A kind of ground that things lie on, such as a terrain, whose shape can come from the things on it
struct FGroundFinderDesc final
{
    /** The kind's id */
    FName Id;

    /** Where the sight line of Input meets this ground without what Entity does to it, such as the bed that a river digs.
     * Unset when what it hit is not such ground. Entity may be invalid */
    TFunction<TOptional<FVector>(class FEntity Entity, const struct FToolViewHit& Hit, const struct FToolViewInput& Input)> Find{};
};

// The button of a mode of the editor, such as Terrain, which opens a panel. What the mode does with the viewport is an
// MEditorMode, which the tool with the panel gives
struct FEditorModeDesc final
{
    /** The mode's id, as mode.<id> starts it */
    FName Id;

    /** Its name, which shows with the mouse on its button */
    FString Name;

    /** What it is for, in one sentence */
    FString Description;

    /** The icon on its button */
    FUIIcon Icon;

    /** The panel that shows its tools. It opens with the mode, and closing it ends the mode */
    FName Panel;

    /** Where its button is: lower numbers first. The first eight have the keys Alt 2 to Alt 9 */
    int32 Order = 100;
};

// A kind of graph that the editor can make, such as the references of an asset
struct FGraphViewDesc final
{
    /** The kind's id. Commands with the menu Graph.<Kind>.Node or Graph.<Kind>.Canvas show in its graphs */
    FName Kind;

    /** Its name for people */
    FString Label;

    /** What it shows, and what its subject is, in one sentence */
    FString Description;

    /** Makes the graph about Subject, such as an asset's name or id. Its boxes need no places */
    TFunction<TResult<struct FGraphPicture>(class IEditorContext& Editor, FStringView Subject)> Make{};
};

// What a module adds to the window of the graphs of one kind, or of every kind: a panel at its left, and problems that only the editor can find
struct FGraphPaneDesc final
{
    /** Its id */
    FName Id;

    /** The kind of the graphs, which is the type of their assets; also for the types that are a kind of it. Empty for every kind */
    FName Kind;

    /** Its name for people, which its tab has when a window has several; empty for one that only adds to the picture of the graph */
    FString Title;

    /** Makes the pane of the window of the asset Asset; may be null for one that only checks */
    TFunction<TUniquePtr<class MGraphPane>(class IEditorContext& Editor, FAssetId Asset)> Create{};

    /** Adds to Out what is wrong with Graph, such as a name that another asset does not have. The nodes show it in red. May be null */
    TFunction<void(class IEditorContext& Editor, const class MGraph& Graph, TArray<struct FGraphProblem>& Out)> Check{};
};

// A tool that an editor module adds to the editor, such as a panel and the state behind it
struct FEditorToolDesc final
{
    /** The tool's id; a tool with one main panel usually gives the panel the same id */
    FName Id;

    /** Makes the tool for the editor Editor when the editor starts; the tool registers its panels */
    TFunction<TUniquePtr<class MEditorTool>(class IEditorContext& Editor)> Create{};
};
