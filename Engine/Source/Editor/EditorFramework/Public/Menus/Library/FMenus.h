#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "Menus/Data/FMenuItem.h"
#include "UI/MUIContext.h"
#include "World/MEntity.h"

// Builds the menu items that the editor's tools share, and runs the ones that run commands
class FMenus final
{
public: // Functions
    FMenus() = delete;

    /** An item that runs the command Id with Arguments, named Label or the command's title; it can be chosen when the command can run */
    [[nodiscard]] static FMenuItem Command(class MEditorContext& Editor, FStringView Id,
        const MCommandArguments& Arguments = {}, FStringView Label = {}, EUITone Tone = EUITone::Normal);

    /** An item that runs Lines as one undo step titled Label, when the command Id can run */
    [[nodiscard]] static FMenuItem Lines(class MEditorContext& Editor, FStringView Id, FStringView Label, TArrayView<const FString> Lines);

    /**
     * An item of the tool that builds the menu, with Tooltip: Action, one of the tool's actions, and Value say which,
     * and its library runs it
     */
    template <typename ActionType>
    [[nodiscard]] static FMenuItem Action(FStringView Label, ActionType Action, bool bChecked = false,
        bool bEnabled = true, FStringView Value = {}, FStringView Tooltip = {})
    {
        FMenuItem Item = FMenuItem(EMenuItemType::Action, Label);
        Item.Tooltip = FString(Tooltip);
        Item.bEnabled = bEnabled;
        Item.bChecked = bChecked;
        Item.Action = static_cast<int32>(Action);
        Item.Value = FString(Value);
        return Item;
    }

    /** Browse to Asset for Asset, an entity's asset; unavailable, with the reason, when Asset is an error */
    [[nodiscard]] static FMenuItem BrowseToAsset(class MEditorContext& Editor, const TResult<FAssetId>& Asset);

    /** An item that cannot be chosen, with Why as its tooltip */
    [[nodiscard]] static FMenuItem Unavailable(FStringView Label, FStringView Why, FStringView Shortcut = {});

    /** A header: small faint text over a separator */
    [[nodiscard]] static FMenuItem Header(FStringView Text);

    /** A section label */
    [[nodiscard]] static FMenuItem Section(FStringView Text);

    /** A separator line */
    [[nodiscard]] static FMenuItem Separator();

    /** A small faint note */
    [[nodiscard]] static FMenuItem Note(FStringView Text);

    /** The start of a submenu named Label */
    [[nodiscard]] static FMenuItem SubmenuBegin(FStringView Label, bool bEnabled = true);

    /** The end of the submenu started last */
    [[nodiscard]] static FMenuItem SubmenuEnd();

    /** A text field holding Value, with Hint, that reports typing as Action, one of the tool's actions */
    template <typename ActionType>
    [[nodiscard]] static FMenuItem Field(FStringView Hint, FStringView Value, ActionType Action, bool bSameLine = false)
    {
        FMenuItem Item = FMenuItem(EMenuItemType::Field, Hint);
        Item.Action = static_cast<int32>(Action);
        Item.Value = FString(Value);
        Item.bSameLine = bSameLine;
        return Item;
    }

    /** The project's prefabs, each an item that places it with Where, such as --parent=Rock, as one undo step */
    static void AddPrefabs(TArray<FMenuItem>& Items, class MEditorContext& Editor, FStringView Where);

    /** Item as it is when bSelected, otherwise greyed with "Select an entity first." as its tooltip */
    [[nodiscard]] static FMenuItem ForSelection(FMenuItem Item, bool bSelected);

    /** Paste: an item when the clipboard holds entities, otherwise one that says it does not */
    [[nodiscard]] static FMenuItem Paste(class MEditorContext& Editor);

    /** Adds Edit and the prefab's name, which opens the prefab, when Entity is part of a prefab instance */
    static void AddEditPrefab(TArray<FMenuItem>& Items, class MEditorContext& Editor, MEntity Entity);

    /** Adds Unpack when Entity is an instance's root, otherwise Make Prefab when bCanMake and its object is saved */
    static void AddPrefabItems(TArray<FMenuItem>& Items, class MEditorContext& Editor, MEntity Entity, bool bCanMake = true);

    /**
     * Adds the commands that modules put in the menu with the extension point Menu, such as Outliner.Context, after a
     * separator and each with a plugin badge. Each gets those of Subject, such as --entity, that it takes as inputs;
     * one that needs an input Subject lacks is left out
     */
    static void AddExtensions(
        TArray<FMenuItem>& Items, class MEditorContext& Editor, FStringView Menu, const MCommandArguments& Subject = {});

    /** Runs Item when it is a command or lines, and nothing for the other types; the text to show, empty for none */
    [[nodiscard]] static TResult<FString> Run(class MEditorContext& Editor, const FMenuItem& Item);
};
