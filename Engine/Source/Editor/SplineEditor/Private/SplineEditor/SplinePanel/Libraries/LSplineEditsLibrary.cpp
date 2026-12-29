#include "SplineEditor/SplinePanel/Libraries/LSplineEditsLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Authoring/Transactions/Objects/MTransactions.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "EditorFramework/EditorRegistries/Registries/MGroundFinderRegistry.h"
#include "SplineEditor/SplinePanel/Objects/MSplineDrag.h"
#include "SplineEditor/SplinePanel/Tools/MSplineTool.h"
#include "UI/Libraries/LUILibrary.h"
#include "World/Debug/Types/DebugTypes.h"
#include "World/Objects/MWorld.h"
#include "World/Splines/Components/CSplineComponent.h"
#include "World/Splines/Objects/MSplinePath.h"
#include "World/Splines/Types/FSplinePoint.h"

/** How near the mouse must be to a point and to the line to take it, in pixels */
static constexpr float PointReach = 10.0f;
static constexpr float CurveReach = 8.0f;

/** The sides of a point's mark, in pixels */
static constexpr float PointMark = 9.0f;
static constexpr float SelectedMark = 13.0f;

/** The width of a new spline's points when it has none to go by, in centimeters */
static constexpr float FirstWidth = 400.0f;

bool LSplineEditsLibrary::HandleInput(FSplinePanelData& Data, IEditorContext& Editor, const FToolViewInput& Input)
{
    const FEntity Entity = FindEntity(Editor);
    if (Entity != Data.Entity)
    {
        Data = FSplinePanelData();
        Data.Entity = Entity;
    }
    Data.Next.Reset();
    const bool bDrawing = IsDrawing(Editor);
    if (!Entity.IsValid() || Editor.IsPlaying() || (!bDrawing && !Editor.GetViewTool().IsEmpty()))
    {
        // The mode ends with the spline it was for
        Data.Hover = FSplineSpot();
        if (bDrawing)
        {
            SetDrawing(Editor, false);
        }
        return false;
    }
    const int32 Count = Entity.GetComponent<CSplineComponent>().Points.Num();
    if (Data.Point >= Count)
    {
        Data.Point = IndexNone;
    }
    Data.Hover = Input.bOver ? FindSpot(Data, Input) : FSplineSpot();
    if (bDrawing)
    {
        Draw(Data, Editor, Input);
        return true;
    }
    if (Input.bOver && Data.Point != IndexNone)
    {
        // Over the picture, Delete takes the point away, not its entity
        LUILibrary::HoldShortcut("Del");
        if (LUILibrary::IsShortcutPressed("Del"))
        {
            RemovePoint(Editor, Entity, Data.Point);
            Data.Point = IndexNone;
            Data.Hover = FSplineSpot();
            return true;
        }
    }
    const bool bCurve = Data.Hover.Handle == ESplineHandle::Curve;
    if (Data.Hover.Handle == ESplineHandle::None || (bCurve && !Input.bCtrl))
    {
        Data.Hover = FSplineSpot();
        return false;
    }
    if (Input.bPressed && Input.bOver)
    {
        Editor.BeginDrag(bCurve ? "Add Spline Point" : Data.Hover.Handle == ESplineHandle::Width ? "Set Spline Width" : "Move Spline Point",
            MakeUnique<MSplineDrag>(Data, Editor));
    }
    return true;
}

void LSplineEditsLibrary::Draw(FSplinePanelData& Data, IEditorContext& Editor, const FToolViewInput& Input)
{
    for (const FStringView Key : {FStringView("Esc"), FStringView("Enter")})
    {
        LUILibrary::HoldShortcut(Key);
        if (LUILibrary::IsShortcutPressed(Key, true))
        {
            SetDrawing(Editor, false);
            Data.Hover = FSplineSpot();
            return;
        }
    }
    if (!Input.bOver)
    {
        return;
    }
    const CSplineComponent& Spline = Data.Entity.GetComponent<CSplineComponent>();
    const bool bOnPoint = Data.Hover.Handle == ESplineHandle::Point;
    const int32 Count = Spline.Points.Num();
    if (bOnPoint && (Data.Hover.Point == 0 || Data.Hover.Point == Count - 1) && Count > 1)
    {
        // On the first point a click closes the line, on the last one it ends it
        if (Input.bPressed)
        {
            if (Data.Hover.Point == 0 && Count > 2 && !Spline.bClosed)
            {
                Change(Editor, Data.Entity, "Close Spline", [](CSplineComponent& Each)
                {
                    Each.bClosed = true;
                });
            }
            SetDrawing(Editor, false);
        }
        return;
    }
    Data.Hover = FSplineSpot();
    Data.Next = FindPlace(Editor, Data.Entity, Input);
    if (Input.bPressed && Data.Next.IsSet())
    {
        const FVector Local = Data.Entity.ComputeWorldTransform().InverseTransformPosition(*Data.Next);
        AddPoint(Editor, Data.Entity, FSplinePoint(Local, Count > 0 ? Spline.Points.Last().Width : FirstWidth));
        Data.Point = Count;
    }
}

FSplineSpot LSplineEditsLibrary::FindSpot(const FSplinePanelData& Data, const FToolViewInput& Input)
{
    FSplineSpot Best;
    const CSplineComponent& Spline = Data.Entity.GetComponent<CSplineComponent>();
    const FTransform World = Data.Entity.ComputeWorldTransform();
    float Nearest = PointReach;
    const auto Compare = [&Best, &Nearest, &Input](ESplineHandle Handle, int32 Point, const FVector& Location)
    {
        const float Pixels = Input.GetPixels(Location);
        if (Pixels <= Nearest)
        {
            Nearest = Pixels;
            Best.Handle = Handle;
            Best.Point = Point;
            Best.Location = Location;
        }
    };
    if (Data.Point != IndexNone && Spline.Points.Num() > 1)
    {
        FVector Left;
        FVector Right;
        GetWidthEnds(Data.Entity, Data.Point, Left, Right);
        Compare(ESplineHandle::Width, Data.Point, Left);
        Compare(ESplineHandle::Width, Data.Point, Right);
    }
    for (int32 Index = 0; Index < Spline.Points.Num(); ++Index)
    {
        Compare(ESplineHandle::Point, Index, World.TransformPosition(Spline.Points[Index].Location));
    }
    if (Best.Handle != ESplineHandle::None)
    {
        return Best;
    }
    const MSplinePath Path(Spline, World);
    const TArrayView<const FSplinePlace> Places = Path.GetPlaces();
    Nearest = CurveReach;
    for (int32 Index = 0; Index + 1 < Places.Num(); ++Index)
    {
        const float Share = Input.FindNearest(Places[Index].Location, Places[Index + 1].Location);
        const FVector Location = Places[Index].Location + (Places[Index + 1].Location - Places[Index].Location) * Share;
        const float Before = Nearest;
        const float Along = LMathLibrary::Lerp(Places[Index].Point, Places[Index + 1].Point, Share);
        const int32 Point = LMathLibrary::Clamp(static_cast<int32>(LMathLibrary::Floor(Along)), 0, Spline.Points.Num() - 1);
        Compare(ESplineHandle::Curve, Point, Location);
        if (Nearest != Before)
        {
            const FSplinePoint& Next = Spline.Points[(Point + 1) % Spline.Points.Num()];
            Best.Width = LMathLibrary::Lerp(Spline.Points[Point].Width, Next.Width, Along - static_cast<float>(Point));
        }
    }
    return Best;
}

void LSplineEditsLibrary::AddShapes(const FSplinePanelData& Data, IEditorContext& Editor, FColor Color, TArray<FDebugShape>& Out)
{
    // An undo, or another panel, can take the spline away after the last look at the mouse
    const FEntity Entity = FindEntity(Editor);
    if (!Entity.IsValid() || Entity != Data.Entity || Editor.IsPlaying())
    {
        return;
    }
    const CSplineComponent& Spline = Data.Entity.GetComponent<CSplineComponent>();
    const FTransform World = Data.Entity.ComputeWorldTransform();
    const auto AddLine = [&Out](const FVector& From, const FVector& To, float Thickness, FColor LineColor)
    {
        FDebugShape& Line = Out.Emplace();
        Line.Type = EDebugShape::Line3D;
        Line.From = From;
        Line.To = To;
        Line.Thickness = Thickness;
        Line.bOnTop = true;
        Line.Color = LineColor;
    };
    const auto AddPoint = [&Out](const FVector& Location, float Side, FColor PointColor)
    {
        FDebugShape& Point = Out.Emplace();
        Point.Type = EDebugShape::Point3D;
        Point.From = Location;
        Point.Thickness = Side;
        Point.bOnTop = true;
        Point.Color = PointColor;
    };
    const auto GetSide = [](const FSplinePlace& Place)
    {
        return FVector::CrossProduct(FVector::Up(), Place.Direction).GetSafeNormal() * (Place.Width * 0.5f);
    };
    const MSplinePath Path(Spline, World);
    const TArrayView<const FSplinePlace> Places = Path.GetPlaces();
    for (int32 Index = 0; Index + 1 < Places.Num(); ++Index)
    {
        const FSplinePlace& From = Places[Index];
        const FSplinePlace& To = Places[Index + 1];
        AddLine(From.Location, To.Location, 2.0f, Color);
        AddLine(From.Location + GetSide(From), To.Location + GetSide(To), 1.0f, Color.WithAlpha(110));
        AddLine(From.Location - GetSide(From), To.Location - GetSide(To), 1.0f, Color.WithAlpha(110));
    }
    for (int32 Index = 0; Index < Spline.Points.Num(); ++Index)
    {
        const bool bHot = Data.Hover.Handle == ESplineHandle::Point && Data.Hover.Point == Index;
        const bool bSelected = Data.Point == Index;
        const FVector Location = World.TransformPosition(Spline.Points[Index].Location);
        AddPoint(Location, bSelected || bHot ? SelectedMark : PointMark, bSelected ? FColor::White() : Color);
    }
    if (Data.Point != IndexNone && Spline.Points.IsValidIndex(Data.Point) && Spline.Points.Num() > 1)
    {
        FVector Left;
        FVector Right;
        GetWidthEnds(Data.Entity, Data.Point, Left, Right);
        AddLine(Left, Right, 1.0f, FColor::White());
        AddPoint(Left, PointMark, FColor::White());
        AddPoint(Right, PointMark, FColor::White());
    }
    if (Data.Hover.Handle == ESplineHandle::Curve)
    {
        AddPoint(Data.Hover.Location, SelectedMark, FColor::White());
    }
    if (Data.Next.IsSet())
    {
        if (!Spline.Points.IsEmpty())
        {
            AddLine(World.TransformPosition(Spline.Points.Last().Location), *Data.Next, 1.0f, FColor::White());
        }
        AddPoint(*Data.Next, SelectedMark, FColor::White());
    }
}

FEntity LSplineEditsLibrary::FindEntity(const IEditorContext& Editor)
{
    const FEntity Entity = Editor.GetSelection();
    return Entity.IsValid() && Entity.HasComponent<CSplineComponent>() ? Entity : FEntity();
}

bool LSplineEditsLibrary::IsDrawing(const IEditorContext& Editor)
{
    return Editor.GetViewTool() == MSplineTool::ToolId;
}

void LSplineEditsLibrary::SetDrawing(IEditorContext& Editor, bool bDrawing)
{
    if (bDrawing || IsDrawing(Editor))
    {
        Editor.SetViewTool(bDrawing ? MSplineTool::ToolId : FName());
    }
}

void LSplineEditsLibrary::AddPoint(IEditorContext& Editor, FEntity Entity, const FSplinePoint& Point, int32 Index)
{
    Change(Editor, Entity, "Add Spline Point", [&Point, Index](CSplineComponent& Spline)
    {
        const int32 Count = Spline.Points.Num();
        Spline.Points.Insert(Point, Index == IndexNone ? Count : LMathLibrary::Clamp(Index, 0, Count));
    });
}

void LSplineEditsLibrary::RemovePoint(IEditorContext& Editor, FEntity Entity, int32 Index)
{
    Change(Editor, Entity, "Delete Spline Point", [Index](CSplineComponent& Spline)
    {
        if (Spline.Points.IsValidIndex(Index))
        {
            Spline.Points.RemoveAt(Index);
        }
    });
}

void LSplineEditsLibrary::Change(
    IEditorContext& Editor, FEntity Entity, FStringView Title, const TFunction<void(CSplineComponent&)>& Change)
{
    MTransactions& Transactions = Editor.GetTransactions();
    Transactions.Begin(Title, EChangeSource::Editor);
    Transactions.Modify(Entity);
    Change(Entity.EditComponent<CSplineComponent>());
    Transactions.End();
}

TOptional<FVector> LSplineEditsLibrary::FindPlace(IEditorContext& Editor, FEntity Entity, const FToolViewInput& Input)
{
    return Editor.GetApplication().GetRegistries().GetRegistry<MGroundFinderRegistry>().FindPlace(Entity, Input);
}

void LSplineEditsLibrary::GetWidthEnds(FEntity Entity, int32 Index, FVector& OutLeft, FVector& OutRight)
{
    const CSplineComponent& Spline = Entity.GetComponent<CSplineComponent>();
    const FTransform World = Entity.ComputeWorldTransform();
    const MSplinePath Path(Spline, World);
    const FVector Middle = World.TransformPosition(Spline.Points[Index].Location);
    const FSplinePlace Place = Path.FindNearest(Middle);
    const float Scale = LMathLibrary::Max(LMathLibrary::Abs(World.Scale.X), LMathLibrary::Abs(World.Scale.Y));
    const FVector Side = FVector::CrossProduct(FVector::Up(), Place.Direction).GetSafeNormal()
        * (Spline.Points[Index].Width * Scale * 0.5f);
    OutLeft = Middle - Side;
    OutRight = Middle + Side;
}
