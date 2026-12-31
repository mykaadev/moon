#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "GameUI/Objects/MWidgetLayout.h"
#include "GameUI/Objects/MWidgetWords.h"
#include "GameUI/Types/FWidgetHold.h"
#include "GameUI/Types/FWidgetPath.h"
#include "GameUI/Types/FWidgetStyleSet.h"
#include "GameUI/Types/FWidgetTree.h"
#include "GameUI/Types/GameUITypes.h"
#include "Input/Objects/MPointerOwner.h"
#include "UI/Types/FUIFont.h"
#include "UI/Types/UITypes.h"

// A screen of game UI from a .widget asset and its .style asset, drawn each frame
class MWidgetScreen final : public MPointerOwner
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

    [[nodiscard]] bool ClaimPointer(const FPointer& Pointer) override;
    void HoldPointer(const FPointer& Pointer) override;
    void ReleasePointer(const FPointer& Pointer) override;
    [[nodiscard]] bool ClaimWheel(FVector2 Position) override;

    /** The button that was clicked or tapped in this frame; empty for none */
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

    /** Points per unit of the screen on a picture of Picture points: as large as its height and its width have room for */
    [[nodiscard]] float GetScale(FVector2 Picture) const;

private: // Functions
    // The screen's drawing reads its tree, layout, styles and assets
    friend class WWidgetScreenWidget;

    /** A screen of WidgetId in InApplication, not loaded yet */
    MWidgetScreen(class MApplication& InApplication, FAssetId InWidgetId);

    /** A press that holds a widget of the screen */
    struct FHeld final
    {
        /** The number of the press */
        uint32 Pointer = 0;

        /** The Id of the widget's place */
        uint64 Widget = 0;

        /** Where the widget is, and the press */
        FWidgetHold Hold;

        /** True from when the finger moves the list instead */
        bool bScrolls = false;
    };

    /** What holds the widget at Place now, or null; nothing for a button that the press went away from */
    [[nodiscard]] const FWidgetHold* FindHold(const FWidgetPlace& Place) const;

    /** Adds what the player uses to the flags: Input.Keys, Input.Gamepad and Input.Touch */
    void AddDeviceFlags();

    /** Reads the files again when one changed since the last drawing */
    void Refresh();

    /** Places each widget, and the words it shows, on a picture of Size with Bindings */
    void Arrange(FVector2 Size, const FWidgetRect& Safe, const FWidgetBindings& Bindings);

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

    /** Whose actions its widgets drive, and which tells it of presses */
    class SInputSubsystem& Input;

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

    /** The presses that hold its widgets */
    TArray<FHeld> Held;

    /** The canvas of the last Draw, in window points */
    FWidgetRect Drawn;

    /** Points per unit of the screen in the last Draw */
    float DrawnScale = 1.0f;

    /** The button that was clicked last */
    FWidgetButton Clicked;

    /** The application's frame of that click */
    uint64 ClickedFrame = 0;

    /** The registry's change count when the screen last looked for changed files */
    uint64 SeenChanges;

    /** The .widget source file, which the UI inspector opens */
    FString WidgetFile;

    /** The .style source file, which the UI inspector names; empty for none */
    FString StyleFile;
};
