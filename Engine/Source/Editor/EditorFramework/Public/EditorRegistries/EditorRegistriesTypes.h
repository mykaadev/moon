#pragma once

#include "AssetEditors/MAssetEditor.h"
#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "Reflection/MStructObject.h"
#include "Strings/FName.h"
#include "Transactions/TransactionsTypes.h"

// What an editor module tells the editor about one asset type it owns
struct FAssetEditorDesc final
{
    /** The asset type, as its runtime module registered it */
    FName Type;

    /** Makes what shows and changes the asset Asset in its tab in the editor Editor */
    TFunction<TUniquePtr<class MAssetEditor>(class MEditorContext& Editor, FAssetId Asset)> Create{};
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
    TFunction<TResult<FAssetValues>(class MEditorContext& Editor, const struct FAssetEntry& Entry)> Read{};

    /** The change of Entry's file that gives it Values, or why it cannot have them; writes nothing */
    TFunction<TResult<FFileEdit>(class MEditorContext& Editor, const struct FAssetEntry& Entry, const FAssetValues& Values)> MakeEdit{};

    /** Shows Values, which the file may not have yet, such as while a value is dragged; may be null */
    TFunction<void(class MEditorContext& Editor, FAssetId Asset, const FAssetValues& Values)> Show{};

    /**
     * Called once after the files of Assets, all of this type, were written with Values, in the same order; may be null.
     * Read no file here that Values can stand for: the first read of a file just written is slow on Windows
     */
    TFunction<void(class MEditorContext& Editor, const TArray<FAssetId>& Assets, const TArray<const FAssetValues*>& Values)> OnSaved{};
};

// What an editor module tells the editor about one component type it owns
struct FComponentEditorDesc final
{
    /** The component's reflected type name; MComponentEditors::Register sets it */
    FName Component;
};

// A named provider of the choices that an Options(...) marker offers, such as a mesh's parts
struct FPropertyOptionsDesc final
{
    /** The name that Options(...) markers use */
    FName Name;
};

// A tool that an editor module adds to the editor, such as a panel and the state behind it
struct FEditorToolDesc final
{
    /** The tool's id; a tool with one main panel usually gives the panel the same id */
    FName Id;

    /** Makes the tool for the editor Editor when the editor starts; the tool registers its panels */
    TFunction<TUniquePtr<class MEditorTool>(class MEditorContext& Editor)> Create{};
};
