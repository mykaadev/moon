#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "GameUI/Data/FWidgetStyleSet.h"
#include "GameUI/Data/FWidgetTree.h"
#include "GameUI/GameUITypes.h"
#include "UI/UITypes.h"

// A screen of game UI from a .widget asset and its .style asset, such as a HUD or a menu: the
// game fills its bindings and draws it each frame, scaled to the picture's height. Its buttons
// make a menu that the keys, a gamepad or the mouse move through. Outside Shipping builds it
// reads its files again when they change
//
//     TResult<TUniquePtr<MWidgetScreen>> Hud = MWidgetScreen::Load(Application.GetRenderAssets(), Application.GetUI(), HudId);
//     Bindings.Texts.Add("Score", "480");
//     Hud.GetValue()->Draw(Painter, Bindings);
class MWidgetScreen final
{
public: // Functions
    /** The screen of the .widget asset WidgetId, with its fonts added to UI */
    [[nodiscard]] static TResult<TUniquePtr<MWidgetScreen>> Load(class MRenderAssets& Assets, class MUIContext& UI, FAssetId WidgetId);

    MWidgetScreen(const MWidgetScreen&) = delete;
    MWidgetScreen& operator=(const MWidgetScreen&) = delete;

    /** Lays the screen out on the painter's area and draws it with Bindings; the mouse focuses and clicks buttons */
    void Draw(class SUIPainter& Painter, const FWidgetBindings& Bindings);

    /** The button clicked during the last Draw; empty for none */
    [[nodiscard]] const FString& GetClickedButton() const { return ClickedButton; }

    /** Moves the focus Step buttons on among the shown ones, such as -1 for the one above, and wraps around */
    void MoveFocus(int32 Step);

    /** Gives the focus to the button Name */
    void Focus(FStringView Name);

    /** The focused button's name; empty when the screen has none shown */
    [[nodiscard]] FString GetFocusedButton() const;

    /** The shown button at Point, in points from the painter's corner, as last drawn; empty for none */
    [[nodiscard]] FString FindButton(FVector2 Point) const;

    /** The widgets */
    [[nodiscard]] const FWidgetTree& GetTree() const { return Tree; }

    /** The text color of the style named Name, so code can pick colors that the style file sets */
    [[nodiscard]] FColor GetStyleColor(FStringView Name) const { return FindStyle(Name).Color; }

    /** The font of the style Name; empty when it has none */
    [[nodiscard]] FUIFont GetStyleFont(FStringView Name) const;

    /** The font size of the style Name on a picture of PictureHeight points */
    [[nodiscard]] float GetStyleFontSize(FStringView Name, float PictureHeight) const { return FindStyle(Name).FontSize * GetScale(PictureHeight); }

    /** Points per unit of the screen on a picture of PictureHeight points */
    [[nodiscard]] float GetScale(float PictureHeight) const { return PictureHeight / Tree.Height; }

private: // Functions
    /** A screen of WidgetId in Assets, not loaded yet */
    MWidgetScreen(class MRenderAssets& InAssets, class MUIContext& InUI, FAssetId InWidgetId);

    /** Reads the files and loads the fonts; keeps the screen as it was when one fails */
    TResult<void> Reload();

    /** Reads the .style asset StylesId into OutStyles, with its file in OutStyleFile; nothing when StylesId is invalid */
    [[nodiscard]] TResult<void> ReadStyles(FAssetId StylesId, FWidgetStyleSet& OutStyles, FString& OutStyleFile) const;

    /** The font of each style of StyleSet that names one, by the style's name */
    [[nodiscard]] TResult<TMap<FString, FUIFont>> LoadFonts(const FWidgetStyleSet& StyleSet) const;

    /** Draws the shown widget at Index of the tree, laid out at Scale points per unit */
    void DrawWidget(class SUIPainter& Painter, int32 Index, const FWidgetBindings& Bindings, float Scale);

    /** Draws Text in Rect, aligned as Node says */
    void DrawText(class SUIPainter& Painter, const FWidgetNode& Node, const FWidgetRect& Rect, FStringView Text, float FontSize, FColor Color) const;

    /** The style Name, or a plain one */
    [[nodiscard]] const FWidgetStyle& FindStyle(FStringView Name) const;

    /** True when a file of the screen changed this frame */
    [[nodiscard]] bool HasChangedFiles() const;

private: // Variables
    /** The assets it reads from */
    class MRenderAssets& Assets;

    /** The UI layer that holds its fonts */
    class MUIContext& UI;

    /** The .widget asset */
    FAssetId WidgetId;

    /** The widgets */
    FWidgetTree Tree;

    /** The styles the widgets name */
    FWidgetStyleSet Styles;

    /** The font of each style, by the style's name */
    TMap<FString, FUIFont> Fonts;

    /** The button clicked during the last Draw */
    FString ClickedButton;

    /** Where each widget was last drawn, in points */
    TArray<FWidgetRect> Rects;

    /** The focused button, by its place in the tree; -1 for none */
    int32 Focused = -1;

    /** The .widget source file, to notice when it changes */
    FString WidgetFile;

    /** The .style source file, to notice when it changes; empty for none */
    FString StyleFile;
};
