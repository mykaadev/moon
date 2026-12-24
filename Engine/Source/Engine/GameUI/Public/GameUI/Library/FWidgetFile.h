#pragma once

#include "Assets/Data/FAssetTable.h"
#include "CoreMinimal.h"
#include "GameUI/Data/FWidgetStyleSet.h"
#include "GameUI/Data/FWidgetTree.h"

class MWidgetTypes;

// Reads and writes .widget and .style files: TOML with a table per widget or style, in draw order
class FWidgetFile final
{
public: // Functions
    FWidgetFile() = delete;

    /** The widgets of a .widget file's Text, made with Types; FileName names it in errors */
    [[nodiscard]] static TResult<FWidgetTree> ParseTree(FStringView Text, FStringView FileName, const MWidgetTypes& Types);

    /** The tables of the .widget file File, whose text is Root, that can hold words: those of texts and buttons, and the values of a game's own widgets */
    [[nodiscard]] static TResult<TArray<FAssetTable>> GetTables(const FTomlNode& Root, FStringView File, const MWidgetTypes& Types);

    /** The text of a .widget file that holds Tree, under Comment */
    [[nodiscard]] static FString WriteTree(const FWidgetTree& Tree, FStringView Comment = {});

    /** The styles of a .style file's Text */
    [[nodiscard]] static TResult<FWidgetStyleSet> ParseStyles(FStringView Text, FStringView FileName);

    /** The text of a .style file that holds Set, under Comment */
    [[nodiscard]] static FString WriteStyles(const FWidgetStyleSet& Set, FStringView Comment = {});

private: // Functions
    /** Reads Table into the reflected Object; an error for a key that only Extra may have */
    [[nodiscard]] static TResult<void> ReadTable(
        const struct FStructInfo& Struct, void* Object, const FTomlNode& Table, FStringView Where, FStringView Extra = {});

    /** One [[Node]] table into Node, whose Name is already read; Tree holds the widgets before it */
    [[nodiscard]] static TResult<void> ReadNode(
        const FTomlNode& Table, const FWidgetTree& Tree, const MWidgetTypes& Types, FStringView Where, FWidgetNode& Node);

    /** The index of the widget named ParentName among Nodes, the last one when names repeat */
    [[nodiscard]] static int32 FindParent(const TArray<FWidgetNode>& Nodes, FStringView ParentName);

    /** The line of each table of Text whose header is Header, counting from 1 */
    [[nodiscard]] static TArray<int32> FindTableLines(FStringView Text, FStringView Header);
};
