#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "GameUI/Data/FWidgetStyleSet.h"
#include "GameUI/Data/FWidgetTree.h"
#include "GameUI/GameUITypes.h"

// A screen of game UI from a .widget asset and its .style asset, such as a HUD or a menu: the
// game fills its bindings and draws it each frame. Its buttons make a menu that a gamepad or
// the keys move through; the focused one is chosen with Confirm. Outside Shipping builds it
// reads its files again when they change
//
//     TResult<TUniquePtr<MWidgetScreen>> Hud = MWidgetScreen::Load(Application.GetAssets(), HudId);
//     Bindings.Texts.Add("Score", "480");
//     Hud.GetValue()->Draw(Renderer, Viewport, Bindings);
class MWidgetScreen final
{
public: // Functions
    /** The screen of the .widget asset WidgetId, with its fonts loaded */
    [[nodiscard]] static TResult<TUniquePtr<MWidgetScreen>> Load(class MAssetManager& Assets, FAssetId WidgetId);

    MWidgetScreen(const MWidgetScreen&) = delete;
    MWidgetScreen& operator=(const MWidgetScreen&) = delete;

    /** Lays the screen out on Screen pixels and draws it with Bindings */
    void Draw(class MRenderer& Renderer, FVector2 Screen, const FWidgetBindings& Bindings);

    /** Moves the focus Step buttons on among the shown ones, such as -1 for the one above, and wraps around */
    void MoveFocus(int32 Step);

    /** Gives the focus to the button Name */
    void Focus(FStringView Name);

    /** The focused button's name; empty when the screen has none shown */
    [[nodiscard]] FString GetFocusedButton() const;

    /** The shown button at Point, as last drawn, such as for a mouse click; empty for none */
    [[nodiscard]] FString FindButton(FVector2 Point) const;

    /** The widgets */
    [[nodiscard]] const FWidgetTree& GetTree() const { return Tree; }

    /** The text color of the style named Name, so code can pick colors that the style file sets */
    [[nodiscard]] FColor GetStyleColor(FStringView Name) const { return FindStyle(Name).Color; }

private:
    /** A screen of WidgetId in Assets, not loaded yet */
    MWidgetScreen(class MAssetManager& InAssets, FAssetId InWidgetId);

    /** Reads the files and loads the fonts */
    TResult<void> Reload();

    /** The style Name, or a plain one */
    [[nodiscard]] const FWidgetStyle& FindStyle(FStringView Name) const;

    /** The font of the style Name; null when it has none */
    [[nodiscard]] const class MFont* FindFont(FStringView Name) const;

    /** True when a file of the screen changed this frame */
    [[nodiscard]] bool HasChangedFiles() const;

private: // Variables
    /** The assets it reads from */
    class MAssetManager& Assets;

    /** The .widget asset */
    FAssetId WidgetId;

    /** The widgets and the styles */
    FWidgetTree Tree;
    FWidgetStyleSet Styles;

    /** The font of each style, by the style's name */
    TMap<FString, TSharedPtr<class MFont>> Fonts;

    /** Where each widget was last drawn */
    TArray<FWidgetRect> Rects;

    /** The focused button, by its place in the tree; -1 for none */
    int32 Focused = -1;

    /** The source files, to notice when they change */
    FString WidgetFile;
    FString StyleFile;
};
