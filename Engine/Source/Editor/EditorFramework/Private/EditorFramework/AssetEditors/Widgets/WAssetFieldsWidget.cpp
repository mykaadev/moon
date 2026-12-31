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
    const FPropertyEditFunction& OnBeforeEdit, FStringView Title)
{
    {
        const WUICanvasWidget Header(FString::Format("Facts.{}Header", Name), FVector2(Width, LUILibrary::Scaled(LUILibrary::GetStyle().Metrics.RowHeight)));
        DrawHeaderRow(Header, Name, Title.IsEmpty() ? Name : Title, 0.0f, nullptr);
    }
    Context.Search = Data.Search;
    const MUIDisabledScope Disabled(Data.bReadOnly);
    return !IsFolded(Data, Name) && WPropertyGridWidget::Draw(FString::Format("Facts.{}", Name), Struct, Object, Context, OnBeforeEdit);
}

bool WAssetFieldsWidget::DrawPart(FStringView Name, FStringView Title, const FStructInfo& Struct, void* Object, FPropertyGridContext Context, FAssetSectionButtons& Buttons)
{
    const bool bBefore = Buttons.bOn;
    {
        const WUICanvasWidget Header(FString::Format("Facts.{}Header", Name), FVector2(Width, LUILibrary::Scaled(LUILibrary::GetStyle().Metrics.RowHeight)));
        DrawHeaderRow(Header, Name, Title, 0.0f, Data.bReadOnly ? nullptr : &Buttons);
    }
    Context.Search = Data.Search;
    const MUIDisabledScope Disabled(Data.bReadOnly || !Buttons.bOn);
    const bool bChanged = !Buttons.bRemoved && !IsFolded(Data, Name) && WPropertyGridWidget::Draw(FString::Format("Facts.{}", Name), Struct, Object, Context);
    return bChanged || Buttons.bOn != bBefore || Buttons.bRemoved;
}

void WAssetFieldsWidget::DrawHeader(const WUICanvasWidget& Canvas, FStringView Name, float Top)
{
    DrawHeaderRow(Canvas, Name, Name, Top, nullptr);
}

void WAssetFieldsWidget::DrawHeaderRow(const WUICanvasWidget& Canvas, FStringView Name, FStringView Title, float Top, FAssetSectionButtons* Buttons)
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
            Title, Buttons == nullptr || Buttons->bOn ? Colors.Text : Colors.TextFaint);
    }

    // From the right: the cross, then the eye
    if (Buttons != nullptr)
    {
        const float Room = LUILibrary::Scaled(24.0f);
        const auto DrawButton = [&](int32 Place, EUIIcon Icon, FStringView Id, FStringView Tip)
        {
            const float Right = Width - Room * static_cast<float>(Place);
            const bool bOverButton = bOver && Mouse.X >= Right - Room && Mouse.X < Right;
            Canvas.Icon(Icon, FVector2(Right - Room * 0.5f, Top + RowHeight * 0.5f), LUILibrary::Scaled(12.0f), bOverButton ? Colors.Text : Colors.TextFaint);
            Canvas.Record("button", FString::Format("{}.{}", Name, Id), FVector2(Right - Room, Top), FVector2(Right, Top + RowHeight), Tip, bOverButton);
            if (bOverButton)
            {
                LUILibrary::Tooltip(Tip);
            }
            return bOverButton && Canvas.WasClicked();
        };
        if (DrawButton(0, EUIIcon::X, "Remove", "Remove"))
        {
            Buttons->bRemoved = true;
            return;
        }
        if (DrawButton(1, Buttons->bOn ? EUIIcon::Eye : EUIIcon::EyeOff, "On", Buttons->bOn ? "Leave it out" : "Use it again"))
        {
            Buttons->bOn = !Buttons->bOn;
            return;
        }
    }
    if (bOver && Canvas.WasClicked() && Data.Folded.Remove(Name) == 0)
    {
        Data.Folded.Add(FString(Name));
    }
}

bool WAssetFieldsWidget::IsFolded(const FAssetFieldsData& Data, FStringView Name)
{
    return Data.Search.IsEmpty() && Data.Folded.Contains(Name);
}
