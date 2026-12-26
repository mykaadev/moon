#include "SplineEditor/SplinePanel/Tools/MSplineTool.h"

#include "Authoring/Commands/Libraries/LWorldCommandsLibrary.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "SplineEditor/SplinePanel/Libraries/LSplineEditsLibrary.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Types/FUIPanelDesc.h"
#include "World/Debug/Types/DebugTypes.h"
#include "World/Objects/MWorld.h"
#include "World/Splines/Components/CSplineComponent.h"
#include "World/Splines/Objects/MSplinePath.h"
#include "World/Splines/Types/FSplinePoint.h"

MSplineTool::MSplineTool(IEditorContext& InEditor)
    : MEditorTool(InEditor), Editor(InEditor)
{
    FUIPanelDesc Panel(ToolId, "Spline");
    Panel.Group = FUIPanelGroups::Scene;
    Panel.Icon = EUIIcon::Link;
    Panel.bMainSection = true;
    Panel.DefaultDock = EUIDock::Right;
    Panel.DefaultSize = FVector2(340.0f, 320.0f);
    Panel.Draw = [this]()
    {
        Draw();
    };
    RegisterPanel(MoveTemp(Panel));
    RegisterCommands();
}

bool MSplineTool::HandleViewInput(const FToolViewInput& Input)
{
    return LSplineEditsLibrary::HandleInput(Data, Editor, Input);
}

void MSplineTool::AddViewShapes(TArray<FDebugShape>& Out) const
{
    LSplineEditsLibrary::AddShapes(Data, Editor, LUILibrary::GetStyle().Colors.Accent, Out);
}

void MSplineTool::Draw()
{
    const FEntity Entity = LSplineEditsLibrary::FindEntity(Editor);
    if (!Entity.IsValid())
    {
        const FEntity Selected = Editor.GetSelection();
        LUILibrary::TextWrapped("Select an entity with a Spline to draw or change its line in the viewport.", EUITone::Muted);
        if (Selected.IsValid() && !Editor.IsPlaying())
        {
            LUILibrary::Space();
            if (LUILibrary::Button(FString::Format("Add a Spline to '{}'", Selected.GetName()), EUIButton::Primary, EUIIcon::Plus))
            {
                FCommandArguments Arguments;
                Arguments.SetArgument("entity", LWorldCommandsLibrary::GetReference(Selected));
                Arguments.SetArgument("component", "Spline");
                if (Editor.RunCommand("component.add", Arguments).IsSet())
                {
                    LSplineEditsLibrary::SetDrawing(Editor, true);
                }
            }
        }
        return;
    }
    const CSplineComponent& Spline = Entity.GetComponent<CSplineComponent>();
    LUILibrary::Text(Entity.GetName());
    LUILibrary::Text(FString::Format("{}, {} m long", FString::FormatCount(Spline.Points.Num(), "point", "points"),
                  LMathLibrary::RoundToInt(MSplinePath(Spline, Entity.ComputeWorldTransform()).GetLength() * 0.01f)),
        EUITone::Muted);
    LUILibrary::Space();
    bool bDrawing = LSplineEditsLibrary::IsDrawing(Editor);
    if (LUILibrary::Switch("Draw in the viewport", bDrawing))
    {
        LSplineEditsLibrary::SetDrawing(Editor, bDrawing);
    }
    LUILibrary::Tooltip("Each click adds a point at the end. A click on the first point closes the line. Enter stops");
    bool bClosed = Spline.bClosed;
    if (LUILibrary::Switch("Closed", bClosed))
    {
        LSplineEditsLibrary::Change(Editor, Entity, bClosed ? "Close Spline" : "Open Spline", [bClosed](CSplineComponent& Each)
        {
            Each.bClosed = bClosed;
        });
    }
    LUILibrary::Tooltip("The line goes from its last point back to its first, such as around a lake");
    LUILibrary::Space();
    DrawPoint(Entity);
    LUILibrary::Space();
    LUILibrary::TextWrapped(LSplineEditsLibrary::IsDrawing(Editor)
            ? "Click to add points. Click the last point or press Enter to stop, the first one to close the line."
            : "Drag a point to move it, with Shift up and down. Ctrl and a click on the line adds one, Del takes the "
              "selected one away. The marks beside it set the width.",
        EUITone::Faint);
}

void MSplineTool::DrawPoint(FEntity Entity)
{
    const CSplineComponent& Spline = Entity.GetComponent<CSplineComponent>();
    const int32 Index = Data.Point;
    if (!Spline.Points.IsValidIndex(Index))
    {
        LUILibrary::TextWrapped("Click a point to select it.", EUITone::Muted);
        return;
    }
    const FSplinePoint& Point = Spline.Points[Index];
    LUILibrary::Heading(FString::Format("Point {}", Index + 1));
    LUILibrary::Text(FString::Format("{:.1f} m wide", Point.Width * 0.01f), EUITone::Muted);
    bool bCorner = Point.bCorner;
    if (LUILibrary::Switch("Sharp Corner", bCorner))
    {
        LSplineEditsLibrary::Change(Editor, Entity, "Set Spline Corner", [Index, bCorner](CSplineComponent& Each)
        {
            Each.Points[Index].bCorner = bCorner;
        });
    }
    LUILibrary::Tooltip("On: the line turns sharply here. Off: it bends");
    if (LUILibrary::Button("Delete Point", EUIButton::Secondary, EUIIcon::Trash))
    {
        LSplineEditsLibrary::RemovePoint(Editor, Entity, Index);
        Data.Point = IndexNone;
    }
}

/** The number of a point in Arguments, counted from 1, as an index between 0 and Count; IndexNone when left out */
static TResult<int32> ReadIndex(const FCommandArguments& Arguments, int32 Count)
{
    const FString* const Text = Arguments.FindArgument("point");
    if (Text == nullptr)
    {
        return IndexNone;
    }
    const TOptional<float> Number = Text->ToFloat();
    if (!Number.IsSet() || *Number < 1.0f || *Number > static_cast<float>(Count))
    {
        return MakeError("--point takes a number from 1 to {}, not '{}'.", Count, *Text);
    }
    return static_cast<int32>(*Number) - 1;
}

/** The entity of Arguments, which must have a spline */
static TResult<FEntity> ReadSpline(IEditorContext& Editor, const FCommandArguments& Arguments)
{
    const TResult<FEntity> Entity = LWorldCommandsLibrary::FindEntity(Editor.GetShownWorld(), Arguments.GetArgument("entity"));
    ENGINE_RETURN_IF_ERROR(Entity);
    if (!Entity->HasComponent<CSplineComponent>())
    {
        return MakeError("'{}' has no Spline component.", Entity->GetName());
    }
    return Entity;
}

void MSplineTool::RegisterCommands()
{
    const TFunction<bool()> CanEdit = [this]()
    {
        return !Editor.IsPlaying();
    };
    FCommandDesc Drawing("spline.draw", "Draw Spline");
    Drawing.Category = "Spline";
    Drawing.Description = "Turns drawing the selected entity's spline in the viewport on or off: each click adds a point.";
    Drawing.Inputs.Add(FCommandInput::MakeOptional("on", "bool", "True or false; left out, it switches"));
    Drawing.RunsWhen = "while the game is stopped";
    Drawing.CanRun = CanEdit;
    Drawing.Run = [this](const FCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        const bool bOn = Arguments.FindArgument("on") != nullptr ? Arguments.IsOn("on") : !LSplineEditsLibrary::IsDrawing(Editor);
        if (bOn && !LSplineEditsLibrary::FindEntity(Editor).IsValid())
        {
            return MakeError("Select an entity with a Spline component first.");
        }
        LSplineEditsLibrary::SetDrawing(Editor, bOn);
        return FCommandResult(bOn ? "Clicks in the viewport add points." : "Clicks in the viewport select.");
    };
    RegisterCommand(MoveTemp(Drawing));

    FCommandDesc Add("spline.addPoint", "Add Spline Point");
    Add.Category = "Spline";
    Add.Description = "Adds a point to an entity's spline.";
    Add.Inputs.Add(FCommandInput::MakeRequired("entity", "entity", "The entity's name or #number"));
    Add.Inputs.Add(FCommandInput::MakeRequired("location", "vector", "Where it goes in the entity's space, such as [0, 120, 0]"));
    Add.Inputs.Add(FCommandInput::MakeOptional("width", "number", "How wide the spline is there; left out, as at the last point"));
    Add.Inputs.Add(FCommandInput::MakeOptional("point", "number", "The number it gets, counted from 1; left out, the last one"));
    Add.bUndoable = true;
    Add.RunsWhen = "while the game is stopped";
    Add.CanRun = CanEdit;
    Add.Run = [this](const FCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        const TResult<FEntity> Entity = ReadSpline(Editor, Arguments);
        ENGINE_RETURN_IF_ERROR(Entity);
        const TResult<FVector> Location = LWorldCommandsLibrary::ReadLocation(Arguments, {});
        ENGINE_RETURN_IF_ERROR(Location);
        const TArray<FSplinePoint>& Points = Entity->GetComponent<CSplineComponent>().Points;
        const TResult<int32> Index = ReadIndex(Arguments, Points.Num() + 1);
        ENGINE_RETURN_IF_ERROR(Index);
        FSplinePoint Point = FSplinePoint(*Location);
        Point.Width = Points.IsEmpty() ? Point.Width : Points.Last().Width;
        if (const FString* const Width = Arguments.FindArgument("width"))
        {
            const TOptional<float> Number = Width->ToFloat();
            if (!Number.IsSet() || *Number < 0.0f)
            {
                return MakeError("--width takes a number from 0, not '{}'.", *Width);
            }
            Point.Width = *Number;
        }
        LSplineEditsLibrary::AddPoint(Editor, *Entity, Point, *Index);
        return FCommandResult(FString::Format("The spline of '{}' has {}.", Entity->GetName(),
            FString::FormatCount(Entity->GetComponent<CSplineComponent>().Points.Num(), "point", "points")));
    };
    RegisterCommand(MoveTemp(Add));

    FCommandDesc Delete("spline.deletePoint", "Delete Spline Point");
    Delete.Category = "Spline";
    Delete.Description = "Takes a point out of an entity's spline.";
    Delete.Inputs.Add(FCommandInput::MakeRequired("entity", "entity", "The entity's name or #number"));
    Delete.Inputs.Add(FCommandInput::MakeOptional("point", "number", "Its number, counted from 1; left out, the last one"));
    Delete.bUndoable = true;
    Delete.RunsWhen = "while the game is stopped";
    Delete.CanRun = CanEdit;
    Delete.Run = [this](const FCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        const TResult<FEntity> Entity = ReadSpline(Editor, Arguments);
        ENGINE_RETURN_IF_ERROR(Entity);
        const int32 Count = Entity->GetComponent<CSplineComponent>().Points.Num();
        if (Count == 0)
        {
            return MakeError("The spline of '{}' has no points.", Entity->GetName());
        }
        const TResult<int32> Index = ReadIndex(Arguments, Count);
        ENGINE_RETURN_IF_ERROR(Index);
        LSplineEditsLibrary::RemovePoint(Editor, *Entity, *Index == IndexNone ? Count - 1 : *Index);
        return FCommandResult(FString::Format("The spline of '{}' has {}.", Entity->GetName(),
            FString::FormatCount(Count - 1, "point", "points")));
    };
    RegisterCommand(MoveTemp(Delete));
}
