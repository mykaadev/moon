#include "Sheets/UI/SSheetDialog.h"

#include "Application/MApplication.h"
#include "EditorContext/MEditorContext.h"
#include "Pictures/UI/SPictures.h"
#include "Properties/PropertiesTypes.h"
#include "Properties/UI/SPropertyGrid.h"
#include "Reflection/Library/FReflection.h"
#include "Rendering/MRenderAssets.h"
#include "Rendering/MTexture.h"
#include "Sheets/Library/FSheetAnimations.h"
#include "Sheets/Library/FSheetRows.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"

// The side of the picture of a row, in UI pixels, and the most rows that show without scrolling
static constexpr float PictureSize = 44.0f;
static constexpr int32 ShownRows = 7;

FAssetId SSheetDialog::Draw(FSheetDialogData& Data, MEditorContext& Editor)
{
    if (Data.bOpen)
    {
        Data.bOpen = false;
        SUI::OpenConfirm(DialogId);
    }
    if (!SUI::BeginDialog(DialogId, "Make Animations"))
    {
        return FAssetId();
    }
    SUI::TextWrapped("Each row of the sheet becomes a flipbook. Rows with the same name are the directions of one animation.", EUITone::Muted);
    SUI::Space(4.0f);
    const ESheetOrder Before = Data.Options.Order;
    if (SPropertyGrid::Draw("Animation.SheetOptions", FReflection::GetStruct<FSheetOptions>(), &Data.Options, Editor.MakeGridContext()) && Before != Data.Options.Order)
    {
        FSheetRows::SetOrder(Data.Rows, Data.Options.Order);
    }
    SUI::Space(4.0f);
    const float Line = SUI::Scaled(PictureSize) + SUI::GetItemSpacing().Y;
    SUI::BeginRegion("Animation.SheetRows", FVector2(SUI::GetDialogWidth(), Line * static_cast<float>(FMath::Min(Data.Rows.Num(), ShownRows)) + SUI::GetPanelMargin() * 2.0f), true);
    for (int32 Index = 0; Index < Data.Rows.Num(); ++Index)
    {
        DrawRow(Data, Editor, Index);
    }
    SUI::EndRegion();
    if (!Data.Problem.IsEmpty())
    {
        SUI::TextWrapped(Data.Problem, EUITone::Error);
    }

    FAssetId Made;
    const int32 Named = FSheetAnimations::CountNamed(Data);
    const EUIConfirm Answer = SUI::DialogButtons(Named == 1 ? FString("Make 1 Flipbook") : FString::Format("Make {} Flipbooks", Named), EUIButton::Primary, Named > 0);
    if (Answer == EUIConfirm::Confirmed)
    {
        const TResult<FCommandResult> Result = FSheetAnimations::Make(Data, Editor);
        Data.Problem = Result.IsError() ? Result.GetError().Message : FString();
        Made = Result.IsOk() ? FAssetId(Result->Asset) : FAssetId();
    }
    if (Answer == EUIConfirm::Cancelled || Made.IsValid())
    {
        SUI::CloseDialog();
    }
    SUI::EndDialog();
    return Made;
}

void SSheetDialog::DrawRow(FSheetDialogData& Data, MEditorContext& Editor, int32 Index)
{
    FSheetRow& Row = Data.Rows[Index];
    DrawPicture(Data, Editor, Index);
    SUI::SameLine();
    DrawDirection(Data, Index);
    SUI::SameLine();
    SUI::BeginGroup();
    SUI::Space((PictureSize - SUI::GetFieldHeight() / SUI::Scaled(1.0f)) * 0.5f);
    SUI::SetNextWidth(SUI::GetAvailableSize().X - SUI::Scaled(76.0f));
    const FString Old = Row.Sequence;
    const bool bLoops = Row.bLoop;
    if (SUI::TextField(FString::Format("Name{}", Index), Row.Sequence, "Left out"))
    {
        // The other directions of the animation go with the first one
        for (int32 Next = Index + 1; Next < Data.Rows.Num() && Data.Rows[Next].Sequence == Old && Row.Direction != ESheetDirection::Any; ++Next)
        {
            Data.Rows[Next].Sequence = Row.Sequence;
        }
    }
    SUI::SameLine();
    (void)SUI::Checkbox(FString::Format("Loop##{}", Index), Row.bLoop);
    SUI::EndGroup();
    if (bLoops != Row.bLoop)
    {
        for (FSheetRow& Other : Data.Rows)
        {
            Other.bLoop = Other.Sequence == Row.Sequence ? Row.bLoop : Other.bLoop;
        }
    }
}

void SSheetDialog::DrawPicture(const FSheetDialogData& Data, MEditorContext& Editor, int32 Index)
{
    const float Side = SUI::Scaled(PictureSize);
    const SUICanvas Canvas(FString::Format("Row{}", Index), FVector2(Side, Side));
    Canvas.FillRect(FVector2::Zero(), Canvas.GetSize(), SUI::GetStyle().Colors.Field, SUI::Scaled(3.0f));
    const FSheetRow& Row = Data.Rows[Index];
    MRenderAssets& Assets = Editor.GetApplication().GetSubsystem<MRenderAssets>();
    Assets.RequestTexture(Data.Texture);
    const TSharedPtr<MTexture> Texture = Assets.FindTexture(Data.Texture);
    const float Time = static_cast<float>(Editor.GetApplication().GetRunSeconds());
    const int32 Frame = static_cast<int32>(Time * Data.Options.FramesPerSecond) % Row.Pieces.Num();
    const FSpritePiece* const Piece = Data.Sheet.Pieces.FindByPredicate([&Row, Frame](const FSpritePiece& Other) { return Other.Name == Row.Pieces[Frame]; });
    if (!Texture.IsValid() || Piece == nullptr)
    {
        return;
    }
    const float Room = Side - SUI::Scaled(4.0f);
    const float Scale = FMath::Min(Room / Piece->Size.X, Room / Piece->Size.Y);
    const FVector2 Corner = (Canvas.GetSize() - Piece->Size * Scale) * 0.5f;
    SPictures::DrawPiece(Canvas, *Texture, *Piece, Corner + FVector2(Piece->Size.X * Piece->Pivot.X, Piece->Size.Y * Piece->Pivot.Y) * Scale, Scale);
    if (Canvas.IsHovered())
    {
        SUI::Tooltip(FString::Format("{} frames, from {}", Row.Pieces.Num(), Row.Pieces[0]));
    }
}

void SSheetDialog::DrawDirection(FSheetDialogData& Data, int32 Index)
{
    FSheetRow& Row = Data.Rows[Index];
    const FEnumInfo& Directions = FReflection::GetEnum<ESheetDirection>();
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const FString MenuId = FString::Format("Animation.SheetDirection{}", Index);
    bool bPressed = false;
    {
        const SUICanvas Canvas(FString::Format("Direction{}", Index), FVector2(SUI::Scaled(30.0f), SUI::Scaled(PictureSize)));
        const FVector2 Middle = Canvas.GetSize() * 0.5f;
        const float Radius = SUI::Scaled(12.0f);
        Canvas.FillCircle(Middle, Radius, Canvas.IsHovered() ? Colors.Hover : Colors.Control);
        if (Row.Direction == ESheetDirection::Any)
        {
            Canvas.FillCircle(Middle, SUI::Scaled(2.5f), Colors.TextMuted);
        }
        else
        {
            const float Angle = FMath::DegreesToRadians(FSheetRows::GetAngle(Row.Direction));
            const FVector2 Way = FVector2(FMath::Cos(Angle), -FMath::Sin(Angle));
            const FVector2 Across = FVector2(-Way.Y, Way.X);
            const FVector2 Tip = Middle + Way * (Radius * 0.6f);
            const float Head = Radius * 0.5f;
            Canvas.Line(Middle - Way * (Radius * 0.6f), Tip, Colors.Accent, SUI::Scaled(1.5f));
            Canvas.Line(Tip, Tip - Way * Head + Across * Head, Colors.Accent, SUI::Scaled(1.5f));
            Canvas.Line(Tip, Tip - Way * Head - Across * Head, Colors.Accent, SUI::Scaled(1.5f));
        }
        bPressed = Canvas.WasClicked();
        if (Canvas.IsHovered())
        {
            SUI::Tooltip("Where the character looks in this row");
        }
    }
    if (bPressed)
    {
        SUI::OpenPopupMenu(MenuId);
    }
    if (SUI::BeginPopupMenu(MenuId))
    {
        for (int32 Place = 0; Place < Directions.Names.Num(); ++Place)
        {
            const ESheetDirection Direction = static_cast<ESheetDirection>(Directions.Values[Place]);
            if (SUI::MenuItem(Directions.DisplayNames[Place], "", Direction == Row.Direction))
            {
                Row.Direction = Direction;
            }
        }
        SUI::EndPopupMenu();
    }
}
