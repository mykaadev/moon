#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "GameUI/Objects/MWidgetLayout.h"
#include "GameUI/Objects/MWidgetWords.h"
#include "GameUI/Types/FWidgetPath.h"
#include "GameUI/Types/FWidgetStyleSet.h"
#include "GameUI/Types/FWidgetTree.h"
#include "GameUI/Types/GameUITypes.h"
#include "UI/Types/FUIFont.h"
#include "UI/Types/UITypes.h"

// A screen of game UI from a .widget asset and its .style asset, drawn each frame
class MWidgetScreen final
{
public: // Functions
    /** The screen of the .widget asset WidgetId in Application, with its fonts loaded */
    [[nodiscard]] static TResult<TUniquePtr<MWidgetScreen>> Load(class MApplication& Application, FAssetId WidgetId);

    MWidgetScreen(const MWidgetScreen&) = delete;
    MWidgetScreen& operator=(const MWidgetScreen&) = delete;

    /** Lays the screen out on the canvas's area and draws it with Bindings and the world's values, in the language of the player */
    void Draw(const class WUICanvasWidget& Canvas, const FWidgetBindings& Bindings);

    /** Draws the screen as it is with Bindings alone, for a tool: in the source language, with no mouse, focus or world */
    void DrawPreview(const class WUICanvasWidget& Canvas, const FWidgetBindings& Bindings);

    /** The button clicked during the Draw of this frame or the one before; empty for none */
    [[nodiscard]] const FString& GetClickedButton() const { return GetClicked().Name; }

    /** The item that the clicked button is in, of the list widget List or of the nearest one; IndexNone for none */
    [[nodiscard]] int32 GetClickedItem(FStringView List = {}) const { return GetClicked().GetItem(List); }

    /** Moves the focus Step buttons on among the shown ones, and wraps around */
    void MoveFocus(int32 Step) { Layout.MoveFocus(Step); }

    /** Moves the focus to the nearest button in Direction, such as (0, 1) for down */
    void MoveFocusTowards(FVector2 Direction) { Layout.MoveFocusTowards(Direction); }

    /** Gives the focus to the button Name; to the one in the item Item for a button in a list */
    void Focus(FStringView Name, int32 Item = IndexNone) { Layout.Focus(Name, Item); }

    /** The focused button's name; empty when the screen has none shown */
    [[nodiscard]] FString GetFocusedButton() const { return Layout.GetButton(Layout.GetFocused()).Name; }

    /** The item that the focused button is in, of the list widget List or of the nearest one; IndexNone for none */
    [[nodiscard]] int32 GetFocusedItem(FStringView List = {}) const { return Layout.GetButton(Layout.GetFocused()).GetItem(List); }

    /** The widgets */
    [[nodiscard]] const FWidgetTree& GetTree() const { return Tree; }

    /** The widgets, for a tool that changes them; the next drawing shows the change */
    [[nodiscard]] FWidgetTree& EditTree() { return Tree; }

    /** The styles that the widgets pick from */
    [[nodiscard]] const FWidgetStyleSet& GetStyles() const { return Styles; }

    /** Where the widgets were last drawn */
    [[nodiscard]] const MWidgetLayout& GetLayout() const { return Layout; }

    /** The text color of the style named Name, so code can pick colors that the style file sets */
    [[nodiscard]] FColor GetStyleColor(FStringView Name) const;

    /** The font of the style Name; the font of the tools when it has none */
    [[nodiscard]] FUIFont GetStyleFont(FStringView Name) const;

    /** Points per unit of the screen on a picture of PictureHeight points */
    [[nodiscard]] float GetScale(float PictureHeight) const { return PictureHeight / Tree.Height; }

private: // Functions
    // The screen's drawing reads its tree, layout, styles and assets
    friend class WWidgetScreenWidget;

    /** A screen of WidgetId in InApplication, not loaded yet */
    MWidgetScreen(class MApplication& InApplication, FAssetId InWidgetId);

    /** Reads the files again when one changed since the last drawing */
    void Refresh();

    /** Places each widget, and the words it shows, on a picture of Size with Bindings */
    void Arrange(FVector2 Size, const FWidgetBindings& Bindings);

    /** The button of the last click, while the game can still ask for it */
    [[nodiscard]] const FWidgetButton& GetClicked() const;

    /** Reads the files and loads the fonts; keeps the screen as it was when one fails */
    TResult<void> Reload();

    /** Reads the .style asset StylesId into OutStyles; nothing when StylesId is invalid */
    [[nodiscard]] TResult<void> ReadStyles(FAssetId StylesId, FWidgetStyleSet& OutStyles, FString& OutStyleFile) const;

    /** The font of each style of StyleSet that names one, by the style's name */
    [[nodiscard]] TResult<TMap<FString, FUIFont>> LoadFonts(const FWidgetStyleSet& StyleSet) const;

private: // Variables
    /** The application, whose world gives the values of components */
    class MApplication& Application;

    /** The assets it reads from */
    class SRenderAssetsSubsystem& Assets;

    /** The UI layer that holds its fonts */
    class MUIContext& UI;

    /** Gives the words in the language of the player */
    const class SLocalizationSubsystem& Localization;

    /** The .widget asset */
    FAssetId WidgetId;

    /** The widgets, whose texts stay in the source language */
    FWidgetTree Tree;

    /** The words that the widgets show */
    MWidgetWords Words;

    /** The styles the widgets name */
    FWidgetStyleSet Styles;

    /** The font of each style, by the style's name */
    TMap<FString, FUIFont> Fonts;

    /** The names that components give by themselves */
    TArray<FWidgetPath> Paths;

    /** What the components give */
    FWidgetBindings Found;

    /** Where each widget was last drawn, and the focus */
    MWidgetLayout Layout;

    /** The button that was clicked during the last Draw */
    FWidgetButton Clicked;

    /** The application's frame of the last Draw */
    uint64 DrawnFrame = 0;

    /** The registry's change count when the screen last looked for changed files */
    uint64 SeenChanges;

    /** The .widget source file, which the UI inspector opens */
    FString WidgetFile;

    /** The .style source file, which the UI inspector names; empty for none */
    FString StyleFile;
};
