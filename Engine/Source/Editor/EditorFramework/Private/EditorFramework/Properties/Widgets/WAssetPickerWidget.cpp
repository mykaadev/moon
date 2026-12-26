#include "EditorFramework/Properties/Widgets/WAssetPickerWidget.h"

#include "Assets/Registries/MAssetRegistry.h"
#include "EditorFramework/Menus/Types/FEditorMenus.h"
#include "EditorFramework/Properties/Libraries/LPropertiesStepsLibrary.h"
#include "EditorFramework/Properties/Types/FPropertyPickerMenu.h"
#include "EditorFramework/Thumbnails/Widgets/WAssetThumbnailWidget.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Objects/MUIScopes.h"
#include "UI/Widgets/WUICanvasWidget.h"
#include "UI/Widgets/WUILongListWidget.h"
#include "UI/Widgets/WUIMenuSearchWidget.h"

TOptional<FAssetId> WAssetPickerWidget::Draw(FStringView Id, const FPropertyPickerView& Field,
    const TFunction<FPropertyPickerView()>& GetPicker, FUIIcon Icon, FColor IconColor, float Width, const MAssetRegistry* Assets, FName Type)
{
    // The field, then its menu while open; a pick closes the menu
    const FString MenuId = FString::Format("{}.Choices", Id);
    const TOptional<FAssetId> Dragged = FindDragged(GetPicker, Assets, Type);
    FUIDrop Drop;
    if (DrawField(FString::Format("{}.Picker", Id), Icon, IconColor, Field.Label, Field.bMissing, Field.bFaint, Width,
            Field.Current.IsSet() ? &Field.Current.GetValue() : nullptr, Dragged.IsSet(), Drop))
    {
        LUILibrary::OpenPopupMenu(MenuId);
    }
    if (!Field.Tooltip.IsEmpty())
    {
        LUILibrary::Tooltip(Field.Tooltip);
    }
    if (Drop.bDropped && Dragged.IsSet())
    {
        return Dragged;
    }
    if (!LUILibrary::BeginPopupMenu(MenuId))
    {
        return {};
    }
    FPropertyPickerView Picker;
    const int32 Picked = DrawMenu(Id, GetPicker, Picker);
    if (Picked != IndexNone)
    {
        LUILibrary::ClosePopup();
    }
    LUILibrary::EndPopupMenu();

    // An asset may be gone since the menu opened
    if (!Picker.Assets.IsValidIndex(Picked)
        || (Assets != nullptr && Picker.Assets[Picked].IsValid() && Assets->FindAsset(Picker.Assets[Picked]) == nullptr))
    {
        return {};
    }
    return Picker.Assets[Picked];
}

bool WAssetPickerWidget::DrawField(FStringView Id, FUIIcon Icon, FColor IconColor, FStringView Label, bool bMissing, bool bFaint, float Width,
    const FAssetThumbnailView* Thumbnail, bool bWelcome, FUIDrop& OutDrop)
{
    // A field-like button: the icon or the asset's small picture, the label, and an arrow at the end
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const WUICanvasWidget Picker(Id, FVector2(Width, LUILibrary::GetFieldHeight()));
    const FVector2 Size = Picker.GetSize();
    const float Rounding = LUILibrary::Scaled(3.0f);
    Picker.FillRect(FVector2(0.0f, 0.0f), Size, Picker.IsHovered() ? Colors.Hover : Colors.Field, Rounding);
    Picker.StrokeRect(FVector2(0.0f, 0.0f), Size, bMissing ? Colors.Missing : Colors.ControlLine, 1.0f, Rounding);
    const float TextTop = (Size.Y - LUILibrary::GetLineHeight(EUIFont::Text)) * 0.5f;
    if (Thumbnail != nullptr)
    {
        const float Inset = LUILibrary::Scaled(2.0f);
        WAssetThumbnailWidget::Draw(Picker, *Thumbnail, FVector2(Inset, Inset),
            FVector2(Inset + Size.Y - Inset * 2.0f, Size.Y - Inset), LUILibrary::Scaled(2.0f));
    }
    else if (Icon != EUIIcon::None)
    {
        Picker.Text(FVector2(LUILibrary::Scaled(6.0f), TextTop), LUILibrary::IconText(Icon), bMissing ? Colors.MissingText : IconColor);
    }
    Picker.TextInBox(FVector2(LUILibrary::Scaled(Thumbnail != nullptr || Icon != EUIIcon::None ? 24.0f : 6.0f), TextTop),
        FVector2(Size.X - LUILibrary::Scaled(20.0f), TextTop + LUILibrary::GetLineHeight(EUIFont::Text)), Label,
        bMissing ? Colors.MissingText : (bFaint ? Colors.TextFaint : Colors.Text));
    Picker.Text(FVector2(Size.X - LUILibrary::Scaled(16.0f), TextTop), LUILibrary::IconText(EUIIcon::ChevronDown), Colors.TextFaint);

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

int32 WAssetPickerWidget::DrawMenu(FStringView Id, const FPropertyPickerView& Picker)
{
    // A list that grows with the project has a search on top
    TOptional<WUIMenuSearchWidget> Search;
    if (!Picker.SearchHint.IsEmpty())
    {
        Search.Emplace(Picker.SearchHint, LUILibrary::Scaled(250.0f));
    }
    WUIMenuSearchWidget* const Used = Search.IsSet() ? &Search.GetValue() : nullptr;
    return DrawRows(Id, Picker, Used, FindShown(Picker, Used));
}

int32 WAssetPickerWidget::DrawMenu(FStringView Id, const TFunction<FPropertyPickerView()>& GetPicker, FPropertyPickerView& OutPicker)
{
    // A short list is made in every frame, as what it lists may still load
    FPropertyPickerMenu& Menu = GetOpenMenu();
    const bool bMade = LUILibrary::IsPopupAppearing() || Menu.Id != Id || Menu.Picker.SearchHint.IsEmpty();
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
        WUIMenuSearchWidget Search(Menu.Picker.SearchHint, LUILibrary::Scaled(250.0f));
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

FPropertyPickerMenu& WAssetPickerWidget::GetOpenMenu()
{
    static FPropertyPickerMenu Menu;
    return Menu;
}

TArray<int32> WAssetPickerWidget::FindShown(const FPropertyPickerView& Picker, const WUIMenuSearchWidget* Search)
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

int32 WAssetPickerWidget::DrawRows(FStringView Id, const FPropertyPickerView& Picker, WUIMenuSearchWidget* Search, const TArray<int32>& Shown)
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
            LUILibrary::TextInFont(Group.ToUpper(), EUIFont::Section, EUITone::Faint);
        }
        bool bClicked = false;
        if (!bSkips || !(bNames ? WUILongListWidget::SkipMenuItem() : WUILongListWidget::SkipRow(GetRowSize().Y)))
        {
            bClicked = bNames ? LUILibrary::MenuItem(Picker.Choices[Index], "", Index == Picker.Chosen) : DrawRow(Id, Picker, Index);
        }
        if (bClicked || (Search != nullptr && Search->WasPicked()))
        {
            Picked = Index;
        }
        if (Picker.Tooltips.IsValidIndex(Index) && !Picker.Tooltips[Index].IsEmpty())
        {
            LUILibrary::Tooltip(Picker.Tooltips[Index]);
        }
    }
    return Picked;
}

bool WAssetPickerWidget::DrawRow(FStringView Id, const FPropertyPickerView& Picker, int32 Index)
{
    bool bClicked = false;
    {
        // A row out of view only takes its room, so its picture is not loaded
        const WUICanvasWidget Row(FString::Format("{}.Choice{}", Id, Index), GetRowSize());
        if (Row.IsVisible())
        {
            DrawRowContent(Row, Picker, Index);
        }
        bClicked = Row.WasClicked();
    }

    // Resting on a row shows its picture large
    const bool bAsset = Picker.Assets.IsValidIndex(Index) ? Picker.Assets[Index].IsValid() : Index > 0;
    if (bAsset && LUILibrary::BeginTooltipPanel())
    {
        const FPropertyPickerAsset Asset = DescribeRow(Picker, Index);
        {
            const float Side = LUILibrary::Scaled(128.0f);
            const WUICanvasWidget Preview(FString::Format("{}.Preview", Id), FVector2(Side, Side));
            WAssetThumbnailWidget::Draw(Preview, Asset.Thumbnail, FVector2(0.0f, 0.0f), FVector2(Side, Side), LUILibrary::Scaled(4.0f));
        }
        LUILibrary::TextInFont(Asset.Path, EUIFont::Small, EUITone::Muted);
        LUILibrary::EndTooltipPanel();
    }
    return bClicked;
}

FVector2 WAssetPickerWidget::GetRowSize()
{
    return FVector2(LUILibrary::Scaled(250.0f), LUILibrary::Scaled(36.0f));
}

FPropertyPickerAsset WAssetPickerWidget::DescribeRow(const FPropertyPickerView& Picker, int32 Index)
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

void WAssetPickerWidget::DrawRowContent(const WUICanvasWidget& Row, const FPropertyPickerView& Picker, int32 Index)
{
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const FPropertyPickerAsset Asset = DescribeRow(Picker, Index);
    const FVector2 Size = Row.GetSize();
    const float Inset = LUILibrary::Scaled(3.0f);
    const float PictureSide = Size.Y - Inset * 2.0f;
    const bool bChosen = Index == Picker.Chosen;
    if (bChosen || Row.IsHovered())
    {
        Row.FillRect(FVector2(0.0f, 0.0f), Size, bChosen ? Colors.Accent.WithAlpha(46) : Colors.Hover, LUILibrary::Scaled(3.0f));
    }
    WAssetThumbnailWidget::Draw(Row, Asset.Thumbnail, FVector2(Inset, Inset), FVector2(Inset + PictureSide, Inset + PictureSide), LUILibrary::Scaled(3.0f));
    const float TextLeft = Inset * 3.0f + PictureSide;
    const float NameTop = (Size.Y - LUILibrary::GetLineHeight(EUIFont::Text) - LUILibrary::GetLineHeight(EUIFont::Small)) * 0.5f;
    Row.TextInBox(FVector2(TextLeft, NameTop), FVector2(Size.X - Inset, NameTop + LUILibrary::GetLineHeight(EUIFont::Text)),
        Picker.Choices[Index], Colors.Text);
    {
        const MUIFontScope Small(EUIFont::Small);
        Row.Text(FVector2(TextLeft, NameTop + LUILibrary::GetLineHeight(EUIFont::Text)), Asset.Note, Asset.Thumbnail.Color);
    }
    if (bChosen)
    {
        Row.Text(FVector2(Size.X - LUILibrary::Scaled(20.0f), (Size.Y - LUILibrary::GetLineHeight(EUIFont::Text)) * 0.5f),
            LUILibrary::IconText(EUIIcon::Check), Colors.Accent);
    }
}

TOptional<FAssetId> WAssetPickerWidget::FindDragged(const TFunction<FPropertyPickerView()>& GetPicker, const MAssetRegistry* Assets, FName Type)
{
    // An asset dragged from the Content Browser that the field takes
    const TOptional<FString> Dragged = LUILibrary::GetDragged(FEditorMenus::AssetDrag.GetText());
    if (Assets != nullptr)
    {
        return Dragged.IsSet() ? LPropertiesStepsLibrary::FindDropped(*Assets, Type, Dragged.GetValue()) : TOptional<FAssetId>();
    }
    const TOptional<FAssetId> Id = Dragged.IsSet() ? FAssetId::Parse(Dragged.GetValue()) : TOptional<FAssetId>();
    return Id.IsSet() && Id->IsValid() && GetPicker().Assets.Contains(Id.GetValue()) ? Id : TOptional<FAssetId>();
}
