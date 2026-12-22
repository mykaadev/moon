#include "AssetEditors/UI/SAssetFields.h"

#include "Properties/UI/SPropertyGrid.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"
#include "UI/Widgets/SUIScopes.h"

SAssetFields::SAssetFields(FAssetFieldsData& InData, float InWidth)
    : Data(InData), Width(InWidth)
{
}

bool SAssetFields::Draw(FStringView Name, const FStructInfo& Struct, void* Object, FPropertyGridContext Context,
    const FPropertyEditFunction& OnBeforeEdit)
{
    {
        const SUICanvas Header(FString::Format("Facts.{}Header", Name), FVector2(Width, SUI::Scaled(SUI::GetStyle().Metrics.RowHeight)));
        DrawHeader(Header, Name, 0.0f);
    }
    Context.Search = Data.Search;
    const SUIDisabledScope Disabled(Data.bReadOnly);
    return !IsFolded(Data, Name) && SPropertyGrid::Draw(FString::Format("Facts.{}", Name), Struct, Object, Context, OnBeforeEdit);
}

void SAssetFields::DrawHeader(const SUICanvas& Canvas, FStringView Name, float Top)
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const float RowHeight = SUI::Scaled(SUI::GetStyle().Metrics.RowHeight);
    const FVector2 Mouse = Canvas.GetMousePosition();
    const bool bOver = Canvas.IsHovered() && Mouse.Y >= Top && Mouse.Y < Top + RowHeight;
    Canvas.FillRect(FVector2(0.0f, Top), FVector2(Width, Top + RowHeight), bOver ? Colors.Hover : Colors.Section);
    Canvas.Icon(IsFolded(Data, Name) ? EUIIcon::ChevronRight : EUIIcon::ChevronDown,
        FVector2(SUI::Scaled(12.0f), Top + RowHeight * 0.5f), SUI::Scaled(10.0f), Colors.TextFaint);
    {
        const SUIFontScope Strong(EUIFont::Strong);
        Canvas.Text(FVector2(SUI::Scaled(LabelIndent), Top + FMath::Round((RowHeight - SUI::GetLineHeight(EUIFont::Text)) * 0.5f)),
            Name, Colors.Text);
    }
    if (bOver && Canvas.WasClicked() && Data.Folded.Remove(FString(Name)) == 0)
    {
        Data.Folded.Add(FString(Name));
    }
}

bool SAssetFields::IsFolded(const FAssetFieldsData& Data, FStringView Name)
{
    return Data.Search.IsEmpty() && Data.Folded.Contains(FString(Name));
}
