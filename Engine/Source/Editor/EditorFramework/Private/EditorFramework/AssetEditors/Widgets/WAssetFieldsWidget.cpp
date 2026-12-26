#include "EditorFramework/AssetEditors/Widgets/WAssetFieldsWidget.h"

#include "EditorFramework/Properties/Widgets/WPropertyGridWidget.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Objects/MUIScopes.h"
#include "UI/Widgets/WUICanvasWidget.h"

WAssetFieldsWidget::WAssetFieldsWidget(FAssetFieldsData& InData, float InWidth)
    : Data(InData), Width(InWidth)
{
}

bool WAssetFieldsWidget::Draw(FStringView Name, const FStructInfo& Struct, void* Object, FPropertyGridContext Context,
    const FPropertyEditFunction& OnBeforeEdit)
{
    {
        const WUICanvasWidget Header(FString::Format("Facts.{}Header", Name), FVector2(Width, LUILibrary::Scaled(LUILibrary::GetStyle().Metrics.RowHeight)));
        DrawHeader(Header, Name, 0.0f);
    }
    Context.Search = Data.Search;
    const MUIDisabledScope Disabled(Data.bReadOnly);
    return !IsFolded(Data, Name) && WPropertyGridWidget::Draw(FString::Format("Facts.{}", Name), Struct, Object, Context, OnBeforeEdit);
}

void WAssetFieldsWidget::DrawHeader(const WUICanvasWidget& Canvas, FStringView Name, float Top)
{
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const float RowHeight = LUILibrary::Scaled(LUILibrary::GetStyle().Metrics.RowHeight);
    const FVector2 Mouse = Canvas.GetMousePosition();
    const bool bOver = Canvas.IsHovered() && Mouse.Y >= Top && Mouse.Y < Top + RowHeight;
    Canvas.FillRect(FVector2(0.0f, Top), FVector2(Width, Top + RowHeight), bOver ? Colors.Hover : Colors.Section);
    Canvas.Icon(IsFolded(Data, Name) ? EUIIcon::ChevronRight : EUIIcon::ChevronDown,
        FVector2(LUILibrary::Scaled(12.0f), Top + RowHeight * 0.5f), LUILibrary::Scaled(10.0f), Colors.TextFaint);
    {
        const MUIFontScope Strong(EUIFont::Strong);
        Canvas.Text(FVector2(LUILibrary::Scaled(LabelIndent), Top + LMathLibrary::Round((RowHeight - LUILibrary::GetLineHeight(EUIFont::Text)) * 0.5f)),
            Name, Colors.Text);
    }
    if (bOver && Canvas.WasClicked() && Data.Folded.Remove(FString(Name)) == 0)
    {
        Data.Folded.Add(FString(Name));
    }
}

bool WAssetFieldsWidget::IsFolded(const FAssetFieldsData& Data, FStringView Name)
{
    return Data.Search.IsEmpty() && Data.Folded.Contains(FString(Name));
}
