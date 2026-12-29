#pragma once

#include "Assets/Types/FAssetId.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Core/CoreMinimal.h"
#include "GameUI/Types/FWidgetContent.h"

// A box, which holds other widgets
struct MSTRUCT(DisplayName("Panel"), Tooltip("A box that holds other widgets")) FPanelContent final : public FWidgetContent
{
    [[nodiscard]] bool HoldsWidgets() const override { return true; }
    [[nodiscard]] FUIIcon GetIcon() const override { return EUIIcon::Square; }
};

// A line of words
struct MSTRUCT(DisplayName("Text"), Tooltip("A line of words")) FTextContent : public FWidgetContent
{
    void Draw(const FWidgetDrawing& Drawing) const override;
    [[nodiscard]] const FString* FindText() const override { return &Text; }
    [[nodiscard]] FVector2 GetNewSize() const override { return FVector2(); }
    void StartNew(FStringView Name) override { Text = FString(Name); }
    [[nodiscard]] FUIIcon GetIcon() const override { return EUIIcon::Type; }

    /** The words, where {Name} becomes the text bound to Name. Their category in the language files is that of the screen */
    MPROPERTY(EditAnywhere, Localized("Widgets"), Tooltip("The words. {Score} becomes what the game gives as Score"))
    FString Text;

    /** Where the words sit across the box */
    MPROPERTY(EditAnywhere, Tooltip("Where the words sit in the box"))
    EWidgetAlign Align = EWidgetAlign::Left;
};

// Words that can be chosen
struct MSTRUCT(DisplayName("Button"), Tooltip("Words that the player can choose")) FButtonContent final : public FTextContent
{
    /** The words of a button are in its middle */
    FButtonContent() { Align = EWidgetAlign::Center; }

    [[nodiscard]] bool IsButton() const override { return true; }
    [[nodiscard]] FVector2 GetNewSize() const override { return FVector2(200.0f, 40.0f); }
    [[nodiscard]] FUIIcon GetIcon() const override { return EUIIcon::MousePointer; }
};

// A box that a number fills from the left
struct MSTRUCT(DisplayName("Bar"), Tooltip("A box that a number fills, such as the health")) FBarContent final : public FWidgetContent
{
    void Draw(const FWidgetDrawing& Drawing) const override;
    void AddNames(TArray<FWidgetBindingName>& Names) const override { Names.Emplace(Value, EWidgetBinding::Number); }
    [[nodiscard]] FVector2 GetNewSize() const override { return FVector2(200.0f, 20.0f); }
    void StartNew(FStringView) override { Value = "Value"; }
    [[nodiscard]] FUIIcon GetIcon() const override { return EUIIcon::LayoutPanelTop; }

    /** The number that fills it, by name */
    MPROPERTY(EditAnywhere, DisplayName("Fill"), Tooltip("The number that fills it, from 0 to 1, such as Health, or Player.Health / Player.MaxHealth from a component"))
    FString Value;
};

// A picture
struct MSTRUCT(DisplayName("Image"), Tooltip("A picture")) FImageContent final : public FWidgetContent
{
    void Draw(const FWidgetDrawing& Drawing) const override;
    void AddNames(TArray<FWidgetBindingName>& Names) const override { Names.Emplace(Source, EWidgetBinding::Image); }
    [[nodiscard]] FUIIcon GetIcon() const override { return EUIIcon::Image; }

    /** The picture, when nothing gives another one */
    MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Texture))
    FAssetId Image;

    /** The picture that it shows, by name */
    MPROPERTY(EditAnywhere, DisplayName("Image From"), Tooltip("The name of a picture that the game or a component gives, such as Icon for the items of a list. Empty shows Image"))
    FString Source;
};

// Shows the widgets inside it once for each item of a list that the game or a component gives, such as an inventory or the answers of a talk
struct MSTRUCT(DisplayName("List"), Tooltip("Shows the widgets inside it once for each item, such as an inventory")) FListContent final : public FWidgetContent
{
    void AddNames(TArray<FWidgetBindingName>& Names) const override { Names.Emplace(Items, EWidgetBinding::List); }
    [[nodiscard]] FVector2 Measure(const FWidgetValues& Values) const override;
    void PlaceInside(const FWidgetRect& Box, const FWidgetValues& Values, TArray<FWidgetSlot>& Slots) const override;
    [[nodiscard]] float GetInsideWidth(float Width) const override;
    [[nodiscard]] bool Scrolls() const override { return bScroll; }
    [[nodiscard]] bool HoldsWidgets() const override { return true; }
    [[nodiscard]] FVector2 GetNewSize() const override { return FVector2(300.0f, 200.0f); }
    void StartNew(FStringView) override { Items = "Items"; }
    [[nodiscard]] FUIIcon GetIcon() const override { return EUIIcon::Grid; }

    /** The list whose items it shows, by name */
    MPROPERTY(EditAnywhere, Tooltip("The list that the game gives, or that a component has, such as Inventory.Items"))
    FString Items;

    /** How many items stand beside each other */
    MPROPERTY(EditAnywhere, ClampMin(1.0f), Tooltip("How many items stand beside each other, before the next row"))
    int32 Columns = 1;

    /** The size of an item, in units of the screen; a width of 0 shares the width of the list */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Tooltip("Width and height of an item in units of the screen. A width of 0 shares the width of the list"))
    FVector2 ItemSize = FVector2(0.0f, 40.0f);

    /** The room between items, in units of the screen */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Tooltip("The room between two items"))
    FVector2 Gap = FVector2(4.0f, 4.0f);

    /** True when it cuts items at its edges, and scrolls */
    MPROPERTY(EditAnywhere, Advanced, Tooltip("Cuts the items at its edges and scrolls to the chosen one. Off for items that follow points, such as markers"))
    bool bScroll = true;
};
