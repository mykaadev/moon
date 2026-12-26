#include "AnimationEditor/Sheets/Widgets/WSheetDialogWidget.h"

#include "AnimationEditor/Sheets/Libraries/LSheetAnimationsLibrary.h"
#include "AnimationEditor/Sheets/Libraries/LSheetRowsLibrary.h"
#include "Application/Objects/MApplication.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "EditorFramework/Pictures/Widgets/WPicturesWidget.h"
#include "EditorFramework/Properties/Types/PropertiesTypes.h"
#include "EditorFramework/Properties/Widgets/WPropertyGridWidget.h"
#include "Rendering/Assets/ATextureAsset.h"
#include "Rendering/Subsystems/SRenderAssetsSubsystem.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Widgets/WUICanvasWidget.h"

// The side of the picture of a row, in UI pixels, and the most rows that show without scrolling
static constexpr float PictureSize = 44.0f;
static constexpr int32 ShownRows = 7;

FAssetId WSheetDialogWidget::Draw(FSheetDialogData& Data, IEditorContext& Editor)
{
    if (Data.bOpen)
    {
        Data.bOpen = false;
        LUILibrary::OpenConfirm(DialogId);
    }
    if (!LUILibrary::BeginDialog(DialogId, "Make Animations"))
    {
        return FAssetId();
    }
    LUILibrary::TextWrapped("Each row of the sheet becomes a flipbook. Rows with the same name are the directions of one animation.", EUITone::Muted);
    LUILibrary::Space(4.0f);
    const ESheetOrder Before = Data.Options.Order;
    if (WPropertyGridWidget::Draw("Animation.SheetOptions", LReflectionLibrary::GetStruct<FSheetOptions>(), &Data.Options, Editor.MakeGridContext()) && Before != Data.Options.Order)
    {
        LSheetRowsLibrary::SetOrder(Data.Rows, Data.Options.Order);
    }
    LUILibrary::Space(4.0f);
    const float Line = LUILibrary::Scaled(PictureSize) + LUILibrary::GetItemSpacing().Y;
    LUILibrary::BeginRegion("Animation.SheetRows", FVector2(LUILibrary::GetDialogWidth(), Line * static_cast<float>(LMathLibrary::Min(Data.Rows.Num(), ShownRows)) + LUILibrary::GetPanelMargin() * 2.0f), true);
    for (int32 Index = 0; Index < Data.Rows.Num(); ++Index)
    {
        DrawRow(Data, Editor, Index);
    }
    LUILibrary::EndRegion();
    if (!Data.Problem.IsEmpty())
    {
        LUILibrary::TextWrapped(Data.Problem, EUITone::Error);
    }

    FAssetId Made;
    const int32 Named = LSheetAnimationsLibrary::CountNamed(Data);
    const EUIConfirm Answer = LUILibrary::DialogButtons(Named == 1 ? FString("Make 1 Flipbook") : FString::Format("Make {} Flipbooks", Named), EUIButton::Primary, Named > 0);
    if (Answer == EUIConfirm::Confirmed)
    {
        const TResult<FCommandResult> Result = LSheetAnimationsLibrary::Make(Data, Editor);
        Data.Problem = Result.IsError() ? Result.GetError().Message : FString();
        Made = Result.IsOk() ? FAssetId(Result->Asset) : FAssetId();
    }
    if (Answer == EUIConfirm::Cancelled || Made.IsValid())
    {
        LUILibrary::CloseDialog();
    }
    LUILibrary::EndDialog();
    return Made;
}

void WSheetDialogWidget::DrawRow(FSheetDialogData& Data, IEditorContext& Editor, int32 Index)
{
    FSheetRow& Row = Data.Rows[Index];
    DrawPicture(Data, Editor, Index);
    LUILibrary::SameLine();
    DrawDirection(Data, Index);
    LUILibrary::SameLine();
    LUILibrary::BeginGroup();
    LUILibrary::Space((PictureSize - LUILibrary::GetFieldHeight() / LUILibrary::Scaled(1.0f)) * 0.5f);
    LUILibrary::SetNextWidth(LUILibrary::GetAvailableSize().X - LUILibrary::Scaled(76.0f));
    const FString Old = Row.Sequence;
    const bool bLoops = Row.bLoop;
    if (LUILibrary::TextField(FString::Format("Name{}", Index), Row.Sequence, "Left out"))
    {
        // The other directions of the animation go with the first one
        for (int32 Next = Index + 1; Next < Data.Rows.Num() && Data.Rows[Next].Sequence == Old && Row.Direction != ESheetDirection::Any; ++Next)
        {
            Data.Rows[Next].Sequence = Row.Sequence;
        }
    }
    LUILibrary::SameLine();
    (void)LUILibrary::Checkbox(FString::Format("Loop##{}", Index), Row.bLoop);
    LUILibrary::EndGroup();
    if (bLoops != Row.bLoop)
    {
        for (FSheetRow& Other : Data.Rows)
        {
            Other.bLoop = Other.Sequence == Row.Sequence ? Row.bLoop : Other.bLoop;
        }
    }
}

void WSheetDialogWidget::DrawPicture(const FSheetDialogData& Data, IEditorContext& Editor, int32 Index)
{
    const float Side = LUILibrary::Scaled(PictureSize);
    const WUICanvasWidget Canvas(FString::Format("Row{}", Index), FVector2(Side, Side));
    Canvas.FillRect(FVector2::Zero(), Canvas.GetSize(), LUILibrary::GetStyle().Colors.Field, LUILibrary::Scaled(3.0f));
    const FSheetRow& Row = Data.Rows[Index];
    SRenderAssetsSubsystem& Assets = Editor.GetApplication().GetSubsystem<SRenderAssetsSubsystem>();
    Assets.RequestTexture(Data.Texture);
    const TSharedPtr<ATextureAsset> Texture = Assets.FindTexture(Data.Texture);
    const float Time = static_cast<float>(Editor.GetApplication().GetRunSeconds());
    const int32 Frame = static_cast<int32>(Time * Data.Options.FramesPerSecond) % Row.Pieces.Num();
    const FSpritePiece* const Piece = Data.Sheet.Pieces.FindByPredicate([&Row, Frame](const FSpritePiece& Other) { return Other.Name == Row.Pieces[Frame]; });
    if (!Texture.IsValid() || Piece == nullptr)
    {
        return;
    }
    const float Room = Side - LUILibrary::Scaled(4.0f);
    const float Scale = LMathLibrary::Min(Room / Piece->Size.X, Room / Piece->Size.Y);
    const FVector2 Corner = (Canvas.GetSize() - Piece->Size * Scale) * 0.5f;
    WPicturesWidget::DrawPiece(Canvas, *Texture, *Piece, Corner + FVector2(Piece->Size.X * Piece->Pivot.X, Piece->Size.Y * Piece->Pivot.Y) * Scale, Scale);
    if (Canvas.IsHovered())
    {
        LUILibrary::Tooltip(FString::Format("{} frames, from {}", Row.Pieces.Num(), Row.Pieces[0]));
    }
}

void WSheetDialogWidget::DrawDirection(FSheetDialogData& Data, int32 Index)
{
    FSheetRow& Row = Data.Rows[Index];
    const FEnumInfo& Directions = LReflectionLibrary::GetEnum<ESheetDirection>();
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const FString MenuId = FString::Format("Animation.SheetDirection{}", Index);
    bool bPressed = false;
    {
        const WUICanvasWidget Canvas(FString::Format("Direction{}", Index), FVector2(LUILibrary::Scaled(30.0f), LUILibrary::Scaled(PictureSize)));
        const FVector2 Middle = Canvas.GetSize() * 0.5f;
        const float Radius = LUILibrary::Scaled(12.0f);
        Canvas.FillCircle(Middle, Radius, Canvas.IsHovered() ? Colors.Hover : Colors.Control);
        if (Row.Direction == ESheetDirection::Any)
        {
            Canvas.FillCircle(Middle, LUILibrary::Scaled(2.5f), Colors.TextMuted);
        }
        else
        {
            const float Angle = LMathLibrary::DegreesToRadians(LSheetRowsLibrary::GetAngle(Row.Direction));
            const FVector2 Way = FVector2(LMathLibrary::Cos(Angle), -LMathLibrary::Sin(Angle));
            const FVector2 Across = FVector2(-Way.Y, Way.X);
            const FVector2 Tip = Middle + Way * (Radius * 0.6f);
            const float Head = Radius * 0.5f;
            Canvas.Line(Middle - Way * (Radius * 0.6f), Tip, Colors.Accent, LUILibrary::Scaled(1.5f));
            Canvas.Line(Tip, Tip - Way * Head + Across * Head, Colors.Accent, LUILibrary::Scaled(1.5f));
            Canvas.Line(Tip, Tip - Way * Head - Across * Head, Colors.Accent, LUILibrary::Scaled(1.5f));
        }
        bPressed = Canvas.WasClicked();
        if (Canvas.IsHovered())
        {
            LUILibrary::Tooltip("Where the character looks in this row");
        }
    }
    if (bPressed)
    {
        LUILibrary::OpenPopupMenu(MenuId);
    }
    if (LUILibrary::BeginPopupMenu(MenuId))
    {
        for (int32 Place = 0; Place < Directions.Names.Num(); ++Place)
        {
            const ESheetDirection Direction = static_cast<ESheetDirection>(Directions.Values[Place]);
            if (LUILibrary::MenuItem(Directions.DisplayNames[Place], "", Direction == Row.Direction))
            {
                Row.Direction = Direction;
            }
        }
        LUILibrary::EndPopupMenu();
    }
}
