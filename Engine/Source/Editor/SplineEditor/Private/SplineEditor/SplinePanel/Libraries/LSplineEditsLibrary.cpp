#include "SplineEditor/SplinePanel/Libraries/LSplineEditsLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Authoring/Transactions/Objects/MTransactions.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "EditorFramework/EditorRegistries/Registries/MGroundFinderRegistry.h"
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

/** How near the ground a point must be to slide along it, in pixels */
static constexpr float GroundReach = 24.0f;

/** The sides of a point's mark, in pixels */
static constexpr float PointMark = 9.0f;
static constexpr float SelectedMark = 13.0f;

/** The width of a new spline's points when it has none to go by, in centimeters */
static constexpr float FirstWidth = 400.0f;

/** The place on the line from A to B that is nearest to the sight line of Input */
static FVector FindNearest(const FToolViewInput& Input, const FVector& A, const FVector& B, float& OutShare)
{
    // Both lines without what they have in common with the sight line leave a flat problem
    const FVector Way = B - A;
    const FVector From = A - Input.RayStart;
    const FVector FlatWay = Way - Input.RayDirection * FVector::DotProduct(Way, Input.RayDirection);
    const FVector FlatFrom = From - Input.RayDirection * FVector::DotProduct(From, Input.RayDirection);
    const float Squared = FVector::DotProduct(FlatWay, FlatWay);
    OutShare = Squared > 1.0e-6f ? LMathLibrary::Clamp(-FVector::DotProduct(FlatFrom, FlatWay) / Squared, 0.0f, 1.0f) : 0.0f;
    return A + Way * OutShare;
}

bool LSplineEditsLibrary::HandleInput(FSplinePanelData& Data, IEditorContext& Editor, const FToolViewInput& Input)
{
    const bool bPressed = Input.bHeld && !Data.bWasHeld;
    Data.bWasHeld = Input.bHeld;
    const FEntity Entity = FindEntity(Editor);
    if (Entity != Data.Entity)
    {
        EndDrag(Data, Editor, false);
        Data = FSplinePanelData();
        Data.Entity = Entity;
        Data.bWasHeld = Input.bHeld;
    }
    Data.Next.Reset();
    const bool bDrawing = IsDrawing(Editor);
    if (!Entity.IsValid() || Editor.IsPlaying() || (!bDrawing && !Editor.GetViewTool().IsEmpty()))
    {
        // The mode ends with the spline it was for
        EndDrag(Data, Editor, false);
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
    if (Data.Drag.Spot.Handle != ESplineHandle::None)
    {
        LUILibrary::HoldShortcut("Esc");
        const bool bCancel = LUILibrary::IsShortcutPressed("Esc", true);
        if (bCancel || !Input.bHeld)
        {
            EndDrag(Data, Editor, bCancel);
            return true;
        }
        UpdateDrag(Data, Editor, Input);
        return true;
    }
    Data.Hover = Input.bOver ? FindSpot(Data, Input) : FSplineSpot();
    if (bDrawing)
    {
        Draw(Data, Editor, Input, bPressed);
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
    if (bPressed && Input.bOver)
    {
        BeginDrag(Data, Editor, Input);
    }
    return true;
}

void LSplineEditsLibrary::Draw(FSplinePanelData& Data, IEditorContext& Editor, const FToolViewInput& Input, bool bPressed)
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
        if (bPressed)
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
    if (bPressed && Data.Next.IsSet())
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
        float Share = 0.0f;
        const FVector Location = FindNearest(Input, Places[Index].Location, Places[Index + 1].Location, Share);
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

void LSplineEditsLibrary::BeginDrag(FSplinePanelData& Data, IEditorContext& Editor, const FToolViewInput& Input)
{
    FSplineDrag Drag;
    Drag.Spot = Data.Hover;
    const bool bNew = Drag.Spot.Handle == ESplineHandle::Curve;
    Editor.GetTransactions().Begin(bNew ? "Add Spline Point"
            : Drag.Spot.Handle == ESplineHandle::Width ? "Set Spline Width"
                                                       : "Move Spline Point",
        EChangeSource::Editor);
    Editor.GetTransactions().Modify(Data.Entity);
    if (bNew)
    {
        // The new point is moved in the same step
        const FVector Local = Data.Entity.ComputeWorldTransform().InverseTransformPosition(Drag.Spot.Location);
        Drag.Spot.Point += 1;
        Drag.Spot.Handle = ESplineHandle::Point;
        Data.Entity.EditComponent<CSplineComponent>().Points.Insert(FSplinePoint(Local, Drag.Spot.Width), Drag.Spot.Point);
        Drag.bMoved = true;
    }
    Data.Point = Drag.Spot.Point;
    const TOptional<FVector> Ground =
        Drag.Spot.Handle == ESplineHandle::Point ? FindPlace(Editor, Data.Entity, Input) : TOptional<FVector>();
    Drag.bOnGround = Ground.IsSet() && Input.GetPixels(Drag.Spot.Location) < GroundReach
        && (*Ground - Drag.Spot.Location).Length() < GroundReach * LMathLibrary::Max(Input.PixelSize + Input.PixelGrowth
                * (Drag.Spot.Location - Input.RayStart).Length(), 1.0e-6f) + 1.0f;
    Drag.RayStart = Input.RayStart;
    Drag.RayDirection = Input.RayDirection;
    Drag.Start = Drag.bOnGround ? *Ground : FindFlat(Input, Drag.Spot.Location).Get(Drag.Spot.Location);
    Data.Drag = Drag;
}

void LSplineEditsLibrary::UpdateDrag(FSplinePanelData& Data, IEditorContext& Editor, const FToolViewInput& Input)
{
    FSplineDrag& Drag = Data.Drag;
    const FTransform World = Data.Entity.ComputeWorldTransform();
    if (!Data.Entity.GetComponent<CSplineComponent>().Points.IsValidIndex(Drag.Spot.Point))
    {
        EndDrag(Data, Editor, false);
        return;
    }
    if (Drag.RayStart == Input.RayStart && Drag.RayDirection == Input.RayDirection)
    {
        return;
    }
    Drag.RayStart = Input.RayStart;
    Drag.RayDirection = Input.RayDirection;
    if (Drag.Spot.Handle == ESplineHandle::Width)
    {
        // As far from the point as the mouse is, whichever way the line goes
        FVector Left;
        FVector Right;
        GetWidthEnds(Data.Entity, Drag.Spot.Point, Left, Right);
        const FVector Middle = (Left + Right) * 0.5f;
        const TOptional<FVector> Place = FindFlat(Input, Middle);
        if (!Place.IsSet())
        {
            return;
        }
        const float Shown = FVector::DotProduct(*Place - Middle, (Right - Left).GetSafeNormal());
        const float Scale = LMathLibrary::Max(LMathLibrary::Max(LMathLibrary::Abs(World.Scale.X), LMathLibrary::Abs(World.Scale.Y)), 1.0e-6f);
        const float Width = LMathLibrary::Max(LMathLibrary::Abs(Shown) * 2.0f / Scale, 1.0f);
        if ((*Place - Drag.Start).Length() > Input.PixelSize)
        {
            Drag.bMoved = true;
            Data.Entity.EditComponent<CSplineComponent>().Points[Drag.Spot.Point].Width = Width;
        }
        return;
    }
    FVector Location = Drag.Spot.Location;
    if (Input.bShift)
    {
        // Straight up and down, to where the sight line passes the line through the point
        const FVector Side = FVector::CrossProduct(FVector::Up(), Input.RayDirection);
        const FVector Normal = FVector::CrossProduct(Side, FVector::Up());
        const float Along = FVector::DotProduct(Input.RayDirection, Normal);
        if (LMathLibrary::Abs(Along) < 1.0e-4f)
        {
            return;
        }
        const FVector Shown =
            World.TransformPosition(Data.Entity.GetComponent<CSplineComponent>().Points[Drag.Spot.Point].Location);
        const float Distance = FVector::DotProduct(Shown - Input.RayStart, Normal) / Along;
        Location = FVector(Shown.X, Shown.Y, (Input.RayStart + Input.RayDirection * Distance).Z);

        // From here on it hangs at the height it was given
        Drag.bOnGround = false;
        Drag.Spot.Location = Location;
        Drag.Start = Location;
    }
    else
    {
        const TOptional<FVector> Place =
            Drag.bOnGround ? FindPlace(Editor, Data.Entity, Input) : FindFlat(Input, Drag.Spot.Location);
        if (!Place.IsSet())
        {
            return;
        }
        Location = Drag.Spot.Location + (*Place - Drag.Start);
    }
    const FVector Local = World.InverseTransformPosition(Location);
    const FVector Before = Data.Entity.GetComponent<CSplineComponent>().Points[Drag.Spot.Point].Location;
    if ((Local - Before).Length() > 0.01f)
    {
        Drag.bMoved = true;
        Data.Entity.EditComponent<CSplineComponent>().Points[Drag.Spot.Point].Location = Local;
    }
}

void LSplineEditsLibrary::EndDrag(FSplinePanelData& Data, IEditorContext& Editor, bool bCancel)
{
    if (Data.Drag.Spot.Handle == ESplineHandle::None)
    {
        return;
    }
    const bool bKeep = Data.Drag.bMoved && !bCancel;
    Data.Drag = FSplineDrag();
    if (!Editor.GetTransactions().IsOpen())
    {
        return;
    }
    if (bKeep)
    {
        Editor.GetTransactions().End();
    }
    else
    {
        (void)Editor.GetTransactions().Cancel();
    }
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

TOptional<FVector> LSplineEditsLibrary::FindFlat(const FToolViewInput& Input, const FVector& Point)
{
    if (LMathLibrary::Abs(Input.RayDirection.Z) < 1.0e-4f)
    {
        return {};
    }
    const float Distance = (Point.Z - Input.RayStart.Z) / Input.RayDirection.Z;
    return Distance > 0.0f ? Input.RayStart + Input.RayDirection * Distance : TOptional<FVector>();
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
