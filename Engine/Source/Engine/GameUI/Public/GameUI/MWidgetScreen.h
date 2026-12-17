#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "GameUI/Data/FWidgetPath.h"
#include "GameUI/Data/FWidgetStyleSet.h"
#include "GameUI/Data/FWidgetTree.h"
#include "GameUI/GameUITypes.h"
#include "UI/Data/FUIFont.h"
#include "UI/UITypes.h"

// A screen of game UI from a .widget asset and its .style asset, drawn each frame
class MWidgetScreen final
{
public: // Functions
    /** The screen of the .widget asset WidgetId in Application, with its fonts loaded */
    [[nodiscard]] static TResult<TUniquePtr<MWidgetScreen>> Load(class MApplication& Application, FAssetId WidgetId);

    MWidgetScreen(const MWidgetScreen&) = delete;
    MWidgetScreen& operator=(const MWidgetScreen&) = delete;

    /** Lays the screen out on the canvas's area and draws it with Bindings and the world's values */
    void Draw(const class SUICanvas& Canvas, const FWidgetBindings& Bindings);

    /** Draws the screen as it is with Bindings alone, for a tool: no mouse, focus or world */
    void DrawPreview(const class SUICanvas& Canvas, const FWidgetBindings& Bindings);

    /** The button clicked during the last Draw; empty for none */
    [[nodiscard]] const FString& GetClickedButton() const { return ClickedButton; }

    /** Moves the focus Step buttons on among the shown ones, and wraps around */
    void MoveFocus(int32 Step);

    /** Gives the focus to the button Name */
    void Focus(FStringView Name);

    /** The focused button's name; empty when the screen has none shown */
    [[nodiscard]] FString GetFocusedButton() const;

    /** The shown button at Point, in points from the canvas's corner, as last drawn; empty for none */
    [[nodiscard]] FString FindButton(FVector2 Point) const;

    /** The widgets */
    [[nodiscard]] const FWidgetTree& GetTree() const { return Tree; }

    /** The widgets, for a tool that changes them; the next drawing shows the change */
    [[nodiscard]] FWidgetTree& EditTree() { return Tree; }

    /** The styles that the widgets pick from */
    [[nodiscard]] const FWidgetStyleSet& GetStyles() const { return Styles; }

    /** Where each widget was last drawn, in points from the canvas's corner */
    [[nodiscard]] const TArray<FWidgetRect>& GetRects() const { return Rects; }

    /** The text color of the style named Name, so code can pick colors that the style file sets */
    [[nodiscard]] FColor GetStyleColor(FStringView Name) const;

    /** The font of the style Name; the font of the tools when it has none */
    [[nodiscard]] FUIFont GetStyleFont(FStringView Name) const;

    /** The font size of the style Name on a picture of PictureHeight points */
    [[nodiscard]] float GetStyleFontSize(FStringView Name, float PictureHeight) const;

    /** Points per unit of the screen on a picture of PictureHeight points */
    [[nodiscard]] float GetScale(float PictureHeight) const { return PictureHeight / Tree.Height; }

private: // Functions
    // The screen's drawing reads its tree, rects, styles, focus and assets
    friend class SWidgetScreen;

    /** A screen of WidgetId in InApplication, not loaded yet */
    MWidgetScreen(class MApplication& InApplication, FAssetId InWidgetId);

    /** Reads the files again when one changed in this frame */
    void Refresh();

    /** Places each widget on a picture of Size with Bindings */
    void Arrange(FVector2 Size, const FWidgetBindings& Bindings);

    /** Reads the files and loads the fonts; keeps the screen as it was when one fails */
    TResult<void> Reload();

    /** Reads the .style asset StylesId into OutStyles; nothing when StylesId is invalid */
    [[nodiscard]] TResult<void> ReadStyles(FAssetId StylesId, FWidgetStyleSet& OutStyles, FString& OutStyleFile) const;

    /** The font of each style of StyleSet that names one, by the style's name */
    [[nodiscard]] TResult<TMap<FString, FUIFont>> LoadFonts(const FWidgetStyleSet& StyleSet) const;

    /** True when a file of the screen changed this frame */
    [[nodiscard]] bool HasChangedFiles() const;

private: // Variables
    /** The application, whose world gives the values of components */
    class MApplication& Application;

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

    /** The names that components give by themselves */
    TArray<FWidgetPath> Paths;

    /** What the game gave with what the components give, kept to reuse its memory */
    FWidgetBindings AllBindings;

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
