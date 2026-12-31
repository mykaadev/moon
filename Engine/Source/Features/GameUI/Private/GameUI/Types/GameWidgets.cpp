#include "GameUI/Types/GameWidgets.h"

#include "GameUI/Types/FWidgetDrawing.h"
#include "GameUI/Types/FWidgetHold.h"
#include "GameUI/Types/FWidgetValues.h"
#include "Input/Subsystems/SInputSubsystem.h"
#include "UI/Widgets/WUICanvasWidget.h"

void FTextContent::Draw(const FWidgetDrawing& Drawing) const
{
    Drawing.DrawText(Drawing.Words, Align, Drawing.bFocused || Drawing.Hold != nullptr ? Drawing.Style.FocusColor : Drawing.GetColor(Drawing.Style.Color));
}

void FButtonContent::OnHeld(const FWidgetHold&, SInputSubsystem& Input) const
{
    Input.DriveAction(Action, FVector2(1.0f, 0.0f));
}

void FStickContent::OnHeld(const FWidgetHold& Hold, SInputSubsystem& Input) const
{
    Input.DriveAction(Action, GetValue(Hold));
}

FVector2 FStickContent::GetMiddle(const FWidgetRect& Rect, const FWidgetHold* Hold) const
{
    return bComesToFinger && Hold != nullptr ? Hold->Start : Rect.Position + Rect.Size * 0.5f;
}

FVector2 FStickContent::GetValue(const FWidgetHold& Hold) const
{
    // What is left beyond the dead zone is spread over the whole way, so the value still reaches 1
    const FVector2 Way = (Hold.Position - GetMiddle(Hold.Rect, &Hold)) / LMathLibrary::Max(Reach * Hold.Scale, 1.0f);
    const float Length = Way.Length();
    const float Dead = LMathLibrary::Clamp(DeadZone, 0.0f, 0.99f);
    const float Amount = LMathLibrary::Clamp((Length - Dead) / (1.0f - Dead), 0.0f, 1.0f);
    return Amount > 0.0f ? FVector2(Way.X, -Way.Y) * (Amount / Length) : FVector2::Zero();
}

void FStickContent::Draw(const FWidgetDrawing& Drawing) const
{
    if (bComesToFinger && Drawing.Hold == nullptr)
    {
        return;
    }
    const FVector2 Middle = GetMiddle(Drawing.Rect, Drawing.Hold);
    FVector2 Way = Drawing.Hold != nullptr ? Drawing.Hold->Position - Middle : FVector2::Zero();
    const float Most = Reach * Drawing.Scale;
    if (Way.Length() > Most)
    {
        Way = Way.GetSafeNormal() * Most;
    }
    Drawing.Canvas.FillCircle(Middle, Most, Drawing.Style.Fill);
    Drawing.Canvas.FillCircle(Middle + Way, Knob * Drawing.Scale, Drawing.Hold != nullptr ? Drawing.Style.FocusColor : Drawing.GetColor(Drawing.Style.Color));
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
