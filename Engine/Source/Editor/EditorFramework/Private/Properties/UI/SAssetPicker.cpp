#include "Properties/UI/SAssetPicker.h"

#include "Assets/MAssetRegistry.h"
#include "Menus/FEditorMenus.h"
#include "Properties/Data/FPropertyPickerMenu.h"
#include "Properties/Library/FPropertiesSteps.h"
#include "Thumbnails/UI/SAssetThumbnail.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"
#include "UI/Widgets/SUILongList.h"
#include "UI/Widgets/SUIMenuSearch.h"
#include "UI/Widgets/SUIScopes.h"

TOptional<FAssetId> SAssetPicker::Draw(FStringView Id, const FPropertyPickerView& Field,
    const TFunction<FPropertyPickerView()>& GetPicker, FUIIcon Icon, FColor IconColor, float Width, const MAssetRegistry* Assets, FName Type)
{
    // The field, then its menu while open; a pick closes the menu
    const FString MenuId = FString::Format("{}.Choices", Id);
    const TOptional<FAssetId> Dragged = FindDragged(GetPicker, Assets, Type);
    FUIDrop Drop;
    if (DrawField(FString::Format("{}.Picker", Id), Icon, IconColor, Field.Label, Field.bMissing, Field.bFaint, Width,
            Field.Current.IsSet() ? &Field.Current.GetValue() : nullptr, Dragged.IsSet(), Drop))
    {
        SUI::OpenPopupMenu(MenuId);
    }
    if (!Field.Tooltip.IsEmpty())
    {
        SUI::Tooltip(Field.Tooltip);
    }
    if (Drop.bDropped && Dragged.IsSet())
    {
        return Dragged;
    }
    if (!SUI::BeginPopupMenu(MenuId))
    {
        return {};
    }
    FPropertyPickerView Picker;
    const int32 Picked = DrawMenu(Id, GetPicker, Picker);
    if (Picked != IndexNone)
    {
        SUI::ClosePopup();
    }
    SUI::EndPopupMenu();

    // An asset may be gone since the menu opened
    if (!Picker.Assets.IsValidIndex(Picked)
        || (Assets != nullptr && Picker.Assets[Picked].IsValid() && Assets->FindAsset(Picker.Assets[Picked]) == nullptr))
    {
        return {};
    }
    return Picker.Assets[Picked];
}

bool SAssetPicker::DrawField(FStringView Id, FUIIcon Icon, FColor IconColor, FStringView Label, bool bMissing, bool bFaint, float Width,
    const FAssetThumbnailView* Thumbnail, bool bWelcome, FUIDrop& OutDrop)
{
    // A field-like button: the icon or the asset's small picture, the label, and an arrow at the end
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const SUICanvas Picker(Id, FVector2(Width, SUI::GetFieldHeight()));
    const FVector2 Size = Picker.GetSize();
    const float Rounding = SUI::Scaled(3.0f);
    Picker.FillRect(FVector2(0.0f, 0.0f), Size, Picker.IsHovered() ? Colors.Hover : Colors.Field, Rounding);
    Picker.StrokeRect(FVector2(0.0f, 0.0f), Size, bMissing ? Colors.Missing : Colors.ControlLine, 1.0f, Rounding);
    const float TextTop = (Size.Y - SUI::GetLineHeight(EUIFont::Text)) * 0.5f;
    if (Thumbnail != nullptr)
    {
        const float Inset = SUI::Scaled(2.0f);
        SAssetThumbnail::Draw(Picker, *Thumbnail, FVector2(Inset, Inset),
            FVector2(Inset + Size.Y - Inset * 2.0f, Size.Y - Inset), SUI::Scaled(2.0f));
    }
    else if (Icon != EUIIcon::None)
    {
        Picker.Text(FVector2(SUI::Scaled(6.0f), TextTop), SUI::IconText(Icon), bMissing ? Colors.MissingText : IconColor);
    }
    Picker.TextInBox(FVector2(SUI::Scaled(Thumbnail != nullptr || Icon != EUIIcon::None ? 24.0f : 6.0f), TextTop),
        FVector2(Size.X - SUI::Scaled(20.0f), TextTop + SUI::GetLineHeight(EUIFont::Text)), Label,
        bMissing ? Colors.MissingText : (bFaint ? Colors.TextFaint : Colors.Text));
    Picker.Text(FVector2(Size.X - SUI::Scaled(16.0f), TextTop), SUI::IconText(EUIIcon::ChevronDown), Colors.TextFaint);

    // While an asset it takes is dragged: outlined, and filled while the drag is over it
    if (bWelcome)
    {
        OutDrop = Picker.GetDrop(FEditorMenus::AssetDrag.GetText());
        if (OutDrop.bOver)
        {
            Picker.FillRect(FVector2(0.0f, 0.0f), Size, Colors.Accent.WithAlpha(40), Rounding);
        }
        Picker.StrokeRect(FVector2(0.0f, 0.0f), Size, Colors.Accent, OutDrop.bOver ? 2.0f : 1.0f, Rounding);
    }
    return Picker.WasClicked();
}

int32 SAssetPicker::DrawMenu(FStringView Id, const FPropertyPickerView& Picker)
{
    // A list that grows with the project has a search on top
    TOptional<SUIMenuSearch> Search;
    if (!Picker.SearchHint.IsEmpty())
    {
        Search.Emplace(Picker.SearchHint, SUI::Scaled(250.0f));
    }
    SUIMenuSearch* const Used = Search.IsSet() ? &Search.GetValue() : nullptr;
    return DrawRows(Id, Picker, Used, FindShown(Picker, Used));
}

int32 SAssetPicker::DrawMenu(FStringView Id, const TFunction<FPropertyPickerView()>& GetPicker, FPropertyPickerView& OutPicker)
{
    // A short list is made in every frame, as what it lists may still load
    FPropertyPickerMenu& Menu = GetOpenMenu();
    const bool bMade = SUI::IsPopupAppearing() || Menu.Id != Id || Menu.Picker.SearchHint.IsEmpty();
    if (bMade)
    {
        Menu.Id = FString(Id);
        Menu.Picker = GetPicker();
    }
    int32 Picked = IndexNone;
    if (Menu.Picker.SearchHint.IsEmpty())
    {
        Picked = DrawMenu(Id, Menu.Picker);
    }
    else
    {
        SUIMenuSearch Search(Menu.Picker.SearchHint, SUI::Scaled(250.0f));
        if (bMade || Menu.Search != Search.GetText())
        {
            Menu.Search = Search.GetText();
            Menu.Shown = FindShown(Menu.Picker, &Search);
        }
        Picked = DrawRows(Id, Menu.Picker, &Search, Menu.Shown);
    }
    if (Picked != IndexNone)
    {
        OutPicker = MoveTemp(Menu.Picker);
        Menu = FPropertyPickerMenu();
    }
    return Picked;
}

FPropertyPickerMenu& SAssetPicker::GetOpenMenu()
{
    static FPropertyPickerMenu Menu;
    return Menu;
}

TArray<int32> SAssetPicker::FindShown(const FPropertyPickerView& Picker, const SUIMenuSearch* Search)
{
    TArray<int32> Shown;
    for (int32 Index = 0; Index < Picker.Choices.Num(); ++Index)
    {
        if (Search == nullptr || Search->Shows(Picker.Choices[Index]))
        {
            Shown.Add(Index);
        }
    }
    return Shown;
}

int32 SAssetPicker::DrawRows(FStringView Id, const FPropertyPickerView& Picker, SUIMenuSearch* Search, const TArray<int32>& Shown)
{
    // Without a search the menu is as wide as its widest row, and a group's name takes room of its own: then every row is drawn
    const bool bNames = Picker.Thumbnails.IsEmpty() && !Picker.DescribeAsset;
    const bool bSkips = Search != nullptr && Picker.Groups.IsEmpty();
    int32 Picked = IndexNone;
    FString Group;
    for (const int32 Index : Shown)
    {
        if (Picker.Groups.IsValidIndex(Index) && Picker.Groups[Index] != Group)
        {
            Group = Picker.Groups[Index];
            SUI::TextInFont(Group.ToUpper(), EUIFont::Section, EUITone::Faint);
        }
        bool bClicked = false;
        if (!bSkips || !(bNames ? SUILongList::SkipMenuItem() : SUILongList::SkipRow(GetRowSize().Y)))
        {
            bClicked = bNames ? SUI::MenuItem(Picker.Choices[Index], "", Index == Picker.Chosen) : DrawRow(Id, Picker, Index);
        }
        if (bClicked || (Search != nullptr && Search->WasPicked()))
        {
            Picked = Index;
        }
        if (Picker.Tooltips.IsValidIndex(Index) && !Picker.Tooltips[Index].IsEmpty())
        {
            SUI::Tooltip(Picker.Tooltips[Index]);
        }
    }
    return Picked;
}

bool SAssetPicker::DrawRow(FStringView Id, const FPropertyPickerView& Picker, int32 Index)
{
    bool bClicked = false;
    {
        // A row out of view only takes its room, so its picture is not loaded
        const SUICanvas Row(FString::Format("{}.Choice{}", Id, Index), GetRowSize());
        if (Row.IsVisible())
        {
            DrawRowContent(Row, Picker, Index);
        }
        bClicked = Row.WasClicked();
    }

    // Resting on a row shows its picture large
    const bool bAsset = Picker.Assets.IsValidIndex(Index) ? Picker.Assets[Index].IsValid() : Index > 0;
    if (bAsset && SUI::BeginTooltipPanel())
    {
        const FPropertyPickerAsset Asset = DescribeRow(Picker, Index);
        {
            const float Side = SUI::Scaled(128.0f);
            const SUICanvas Preview(FString::Format("{}.Preview", Id), FVector2(Side, Side));
            SAssetThumbnail::Draw(Preview, Asset.Thumbnail, FVector2(0.0f, 0.0f), FVector2(Side, Side), SUI::Scaled(4.0f));
        }
        SUI::TextInFont(Asset.Path, EUIFont::Small, EUITone::Muted);
        SUI::EndTooltipPanel();
    }
    return bClicked;
}

FVector2 SAssetPicker::GetRowSize()
{
    return FVector2(SUI::Scaled(250.0f), SUI::Scaled(36.0f));
}

FPropertyPickerAsset SAssetPicker::DescribeRow(const FPropertyPickerView& Picker, int32 Index)
{
    if (Picker.DescribeAsset)
    {
        return Picker.DescribeAsset(Picker.Assets[Index]);
    }
    FPropertyPickerAsset Asset;
    Asset.Thumbnail = Picker.Thumbnails[Index];
    Asset.Note = Picker.Notes[Index];
    Asset.Path = Picker.Paths[Index];
    return Asset;
}

void SAssetPicker::DrawRowContent(const SUICanvas& Row, const FPropertyPickerView& Picker, int32 Index)
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const FPropertyPickerAsset Asset = DescribeRow(Picker, Index);
    const FVector2 Size = Row.GetSize();
    const float Inset = SUI::Scaled(3.0f);
    const float PictureSide = Size.Y - Inset * 2.0f;
    const bool bChosen = Index == Picker.Chosen;
    if (bChosen || Row.IsHovered())
    {
        Row.FillRect(FVector2(0.0f, 0.0f), Size, bChosen ? Colors.Accent.WithAlpha(46) : Colors.Hover, SUI::Scaled(3.0f));
    }
    SAssetThumbnail::Draw(Row, Asset.Thumbnail, FVector2(Inset, Inset), FVector2(Inset + PictureSide, Inset + PictureSide), SUI::Scaled(3.0f));
    const float TextLeft = Inset * 3.0f + PictureSide;
    const float NameTop = (Size.Y - SUI::GetLineHeight(EUIFont::Text) - SUI::GetLineHeight(EUIFont::Small)) * 0.5f;
    Row.TextInBox(FVector2(TextLeft, NameTop), FVector2(Size.X - Inset, NameTop + SUI::GetLineHeight(EUIFont::Text)),
        Picker.Choices[Index], Colors.Text);
    {
        const SUIFontScope Small(EUIFont::Small);
        Row.Text(FVector2(TextLeft, NameTop + SUI::GetLineHeight(EUIFont::Text)), Asset.Note, Asset.Thumbnail.Color);
    }
    if (bChosen)
    {
        Row.Text(FVector2(Size.X - SUI::Scaled(20.0f), (Size.Y - SUI::GetLineHeight(EUIFont::Text)) * 0.5f),
            SUI::IconText(EUIIcon::Check), Colors.Accent);
    }
}

TOptional<FAssetId> SAssetPicker::FindDragged(const TFunction<FPropertyPickerView()>& GetPicker, const MAssetRegistry* Assets, FName Type)
{
    // An asset dragged from the Content Browser that the field takes
    const TOptional<FString> Dragged = SUI::GetDragged(FEditorMenus::AssetDrag.GetText());
    if (Assets != nullptr)
    {
        return Dragged.IsSet() ? FPropertiesSteps::FindDropped(*Assets, Type, Dragged.GetValue()) : TOptional<FAssetId>();
    }
    const TOptional<FAssetId> Id = Dragged.IsSet() ? FAssetId::Parse(Dragged.GetValue()) : TOptional<FAssetId>();
    return Id.IsSet() && Id->IsValid() && GetPicker().Assets.Contains(Id.GetValue()) ? Id : TOptional<FAssetId>();
}
