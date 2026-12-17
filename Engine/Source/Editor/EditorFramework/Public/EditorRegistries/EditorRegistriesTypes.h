#pragma once

#include "AssetEditors/MAssetEditor.h"
#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "Strings/FName.h"

// What an editor module tells the editor about one asset type it owns
struct FAssetEditorDesc final
{
    /** The asset type, as its runtime module registered it */
    FName Type;

    /** Makes what shows and changes the asset Asset in its tab in the editor Editor */
    TFunction<TUniquePtr<class MAssetEditor>(class MEditorContext& Editor, FAssetId Asset)> Create{};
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
