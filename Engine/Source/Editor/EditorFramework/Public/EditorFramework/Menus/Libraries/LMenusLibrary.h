#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "EditorFramework/Menus/Types/FMenuItem.h"
#include "UI/Objects/MUIContext.h"
#include "World/Types/FEntity.h"

// Builds the menu items that the editor's tools share, and runs the ones that run commands
class LMenusLibrary final
{
public: // Functions
    LMenusLibrary() = delete;

    /** Makes a menu item that runs the command Id with Arguments; chosen only when it can run */
    [[nodiscard]] static FMenuItem Command(class IEditorContext& Editor, FStringView Id,
        const FCommandArguments& Arguments = {}, FStringView Label = {}, EUITone Tone = EUITone::Normal);

    /** An item that runs Lines as one undo step titled Label, when the command Id can run */
    [[nodiscard]] static FMenuItem Lines(class IEditorContext& Editor, FStringView Id, FStringView Label, TArrayView<const FString> Lines);

    /** Makes an item of the tool that builds the menu, with Tooltip; its library runs Action */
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

    /** Makes an item that switches something on and off; the menu stays open, so that several can be switched in a row */
    template <typename ActionType>
    [[nodiscard]] static FMenuItem Switch(FStringView Label, ActionType InAction, bool bOn, FStringView Value = {}, FStringView Tooltip = {})
    {
        FMenuItem Item = Action(Label, InAction, bOn, true, Value, Tooltip);
        Item.Pick = EMenuItemPick::Switch;
        return Item;
    }

    /** Show in Content Browser for Asset; unavailable with the reason on an error */
    [[nodiscard]] static FMenuItem BrowseToAsset(class IEditorContext& Editor, const TResult<FAssetId>& Asset);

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

    /** The start of a fold named Label, with State at its right: a click shows or hides its items in the same menu */
    [[nodiscard]] static FMenuItem FoldBegin(FStringView Label, FStringView State = {});

    /** The end of the fold started last */
    [[nodiscard]] static FMenuItem FoldEnd();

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

    /** The project's prefabs, each an item that places it with Where */
    static void AddPrefabs(TArray<FMenuItem>& Items, class IEditorContext& Editor, FStringView Where);

    /** Item as it is when bSelected, otherwise greyed with "Select an entity first." as its tooltip */
    [[nodiscard]] static FMenuItem ForSelection(FMenuItem Item, bool bSelected);

    /** Paste: an item when the clipboard holds entities, otherwise one that says it does not */
    [[nodiscard]] static FMenuItem Paste(class IEditorContext& Editor);

    /** Adds Edit and the prefab's name when Entity is part of a prefab instance */
    static void AddEditPrefab(TArray<FMenuItem>& Items, class IEditorContext& Editor, FEntity Entity);

    /** Adds Unpack for an instance's root, otherwise Make Prefab when bCanMake */
    static void AddPrefabItems(TArray<FMenuItem>& Items, class IEditorContext& Editor, FEntity Entity, bool bCanMake = true);

    /** Adds module commands for the menu Menu, skipping any that needs an input Subject lacks */
    static void AddExtensions(
        TArray<FMenuItem>& Items, class IEditorContext& Editor, FStringView Menu, const FCommandArguments& Subject = {});

    /** Runs Item when it is a command or lines; the text to show, if any */
    [[nodiscard]] static TResult<FString> Run(class IEditorContext& Editor, const FMenuItem& Item);
};
