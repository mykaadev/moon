#include "GameUI/Types/GameWidgets.h"

#include "GameUI/Types/FWidgetDrawing.h"
#include "GameUI/Types/FWidgetValues.h"
#include "UI/Widgets/WUICanvasWidget.h"

void FTextContent::Draw(const FWidgetDrawing& Drawing) const
{
    Drawing.DrawText(Drawing.Words, Align, Drawing.bFocused ? Drawing.Style.FocusColor : Drawing.GetColor(Drawing.Style.Color));
}

void FBarContent::Draw(const FWidgetDrawing& Drawing) const
{
    const float* const Number = Drawing.Values.FindNumber(Value);
    const FVector2 Size(Drawing.Rect.Size.X * LMathLibrary::Clamp(Number != nullptr ? *Number : 0.0f, 0.0f, 1.0f), Drawing.Rect.Size.Y);
    Drawing.Canvas.FillRect(Drawing.Rect.Position, Drawing.Rect.Position + Size, Drawing.GetColor(Drawing.Style.Fill));
}

void FImageContent::Draw(const FWidgetDrawing& Drawing) const
{
    const FAssetId* const Given = Drawing.Values.FindImage(Source);
    Drawing.DrawImage(Given != nullptr ? *Given : Image, Drawing.GetColor(Drawing.Style.Color));
}

FVector2 FListContent::Measure(const FWidgetValues& Values) const
{
    const TArray<FWidgetBindings>* const Given = Values.FindList(Items);
    if (Given == nullptr || Given->IsEmpty())
    {
        return FVector2();
    }
    const int32 Across = LMathLibrary::Min(LMathLibrary::Max(Columns, 1), Given->Num());
    const int32 Rows = (Given->Num() - 1) / LMathLibrary::Max(Columns, 1) + 1;
    return FVector2(static_cast<float>(Across) * (ItemSize.X + Gap.X) - Gap.X, static_cast<float>(Rows) * (ItemSize.Y + Gap.Y) - Gap.Y);
}

void FListContent::PlaceInside(const FWidgetRect& Box, const FWidgetValues& Values, TArray<FWidgetSlot>& Slots) const
{
    const TArray<FWidgetBindings>* const Given = Values.FindList(Items);
    const int32 Across = LMathLibrary::Max(Columns, 1);
    const FVector2 Size(GetInsideWidth(Box.Size.X), ItemSize.Y);
    for (int32 Item = 0; Given != nullptr && Item < Given->Num(); ++Item)
    {
        FWidgetSlot& Slot = Slots.Emplace(Box);
        Slot.Box.Position += FVector2(static_cast<float>(Item % Across), static_cast<float>(Item / Across)) * (Size + Gap);
        Slot.Box.Size = Size;
        Slot.Item = Item;
        Slot.Values = &(*Given)[Item];
    }
}

float FListContent::GetInsideWidth(float Width) const
{
    const float Across = static_cast<float>(LMathLibrary::Max(Columns, 1));
    return ItemSize.X > 0.0f ? ItemSize.X : LMathLibrary::Max((Width - Gap.X * (Across - 1.0f)) / Across, 0.0f);
}
