#include "SplinePanel/UI/SSplinePanel.h"

#include "Commands/Library/FWorldCommands.h"
#include "Commands/MCommandArguments.h"
#include "Debug/DebugTypes.h"
#include "EditorContext/MEditorContext.h"
#include "SplinePanel/Library/FSplineEdits.h"
#include "Splines/MSplinePath.h"
#include "UI/Data/FUIPanelDesc.h"
#include "UI/Widgets/SUI.h"
#include "World/MWorld.h"

SSplinePanel::SSplinePanel(MEditorContext& InEditor)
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

bool SSplinePanel::HandleViewInput(const FToolViewInput& Input)
{
    return FSplineEdits::HandleInput(Data, Editor, Input);
}

void SSplinePanel::AddViewShapes(TArray<FDebugShape>& Out) const
{
    FSplineEdits::AddShapes(Data, Editor, SUI::GetStyle().Colors.Accent, Out);
}

void SSplinePanel::Draw()
{
    const MEntity Entity = FSplineEdits::FindEntity(Editor);
    if (!Entity.IsValid())
    {
        const MEntity Selected = Editor.GetSelection();
        SUI::TextWrapped("Select an entity with a Spline to draw or change its line in the viewport.", EUITone::Muted);
        if (Selected.IsValid() && !Editor.IsPlaying())
        {
            SUI::Space();
            if (SUI::Button(FString::Format("Add a Spline to '{}'", Selected.GetName()), EUIButton::Primary, EUIIcon::Plus))
            {
                MCommandArguments Arguments;
                Arguments.SetArgument("entity", FWorldCommands::GetReference(Selected));
                Arguments.SetArgument("component", "Spline");
                if (Editor.RunCommand("component.add", Arguments).IsSet())
                {
                    FSplineEdits::SetDrawing(Editor, true);
                }
            }
        }
        return;
    }
    const FSplineComponent& Spline = Entity.GetComponent<FSplineComponent>();
    SUI::Text(Entity.GetName());
    SUI::Text(FString::Format("{}, {} m long", FString::FormatCount(Spline.Points.Num(), "point", "points"),
                  FMath::RoundToInt(MSplinePath(Spline, Entity.ComputeWorldTransform()).GetLength() * 0.01f)),
        EUITone::Muted);
    SUI::Space();
    bool bDrawing = FSplineEdits::IsDrawing(Editor);
    if (SUI::Switch("Draw in the viewport", bDrawing))
    {
        FSplineEdits::SetDrawing(Editor, bDrawing);
    }
    SUI::Tooltip("Each click adds a point at the end. A click on the first point closes the line. Enter stops");
    bool bClosed = Spline.bClosed;
    if (SUI::Switch("Closed", bClosed))
    {
        FSplineEdits::Change(Editor, Entity, bClosed ? "Close Spline" : "Open Spline", [bClosed](FSplineComponent& Each)
        {
            Each.bClosed = bClosed;
        });
    }
    SUI::Tooltip("The line goes from its last point back to its first, such as around a lake");
    SUI::Space();
    DrawPoint(Entity);
    SUI::Space();
    SUI::TextWrapped(FSplineEdits::IsDrawing(Editor)
            ? "Click to add points. Click the last point or press Enter to stop, the first one to close the line."
            : "Drag a point to move it, with Shift up and down. Ctrl and a click on the line adds one, Del takes the "
              "selected one away. The marks beside it set the width.",
        EUITone::Faint);
}

void SSplinePanel::DrawPoint(MEntity Entity)
{
    const FSplineComponent& Spline = Entity.GetComponent<FSplineComponent>();
    const int32 Index = Data.Point;
    if (!Spline.Points.IsValidIndex(Index))
    {
        SUI::TextWrapped("Click a point to select it.", EUITone::Muted);
        return;
    }
    const FSplinePoint& Point = Spline.Points[Index];
    SUI::Heading(FString::Format("Point {}", Index + 1));
    SUI::Text(FString::Format("{:.1f} m wide", Point.Width * 0.01f), EUITone::Muted);
    bool bCorner = Point.bCorner;
    if (SUI::Switch("Sharp Corner", bCorner))
    {
        FSplineEdits::Change(Editor, Entity, "Set Spline Corner", [Index, bCorner](FSplineComponent& Each)
        {
            Each.Points[Index].bCorner = bCorner;
        });
    }
    SUI::Tooltip("On: the line turns sharply here. Off: it bends");
    if (SUI::Button("Delete Point", EUIButton::Secondary, EUIIcon::Trash))
    {
        FSplineEdits::RemovePoint(Editor, Entity, Index);
        Data.Point = IndexNone;
    }
}

/** The number of a point in Arguments, counted from 1, as an index between 0 and Count; IndexNone when left out */
static TResult<int32> ReadIndex(const MCommandArguments& Arguments, int32 Count)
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
static TResult<MEntity> ReadSpline(MEditorContext& Editor, const MCommandArguments& Arguments)
{
    const TResult<MEntity> Entity = FWorldCommands::FindEntity(Editor.GetShownWorld(), Arguments.GetArgument("entity"));
    ENGINE_RETURN_IF_ERROR(Entity);
    if (!Entity->HasComponent<FSplineComponent>())
    {
        return MakeError("'{}' has no Spline component.", Entity->GetName());
    }
    return Entity;
}

void SSplinePanel::RegisterCommands()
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
    Drawing.Run = [this](const MCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        const bool bOn = Arguments.FindArgument("on") != nullptr ? Arguments.IsOn("on") : !FSplineEdits::IsDrawing(Editor);
        if (bOn && !FSplineEdits::FindEntity(Editor).IsValid())
        {
            return MakeError("Select an entity with a Spline component first.");
        }
        FSplineEdits::SetDrawing(Editor, bOn);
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
    Add.Run = [this](const MCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        const TResult<MEntity> Entity = ReadSpline(Editor, Arguments);
        ENGINE_RETURN_IF_ERROR(Entity);
        const TResult<FVector> Location = FWorldCommands::ReadLocation(Arguments, {});
        ENGINE_RETURN_IF_ERROR(Location);
        const TArray<FSplinePoint>& Points = Entity->GetComponent<FSplineComponent>().Points;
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
        FSplineEdits::AddPoint(Editor, *Entity, Point, *Index);
        return FCommandResult(FString::Format("The spline of '{}' has {}.", Entity->GetName(),
            FString::FormatCount(Entity->GetComponent<FSplineComponent>().Points.Num(), "point", "points")));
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
    Delete.Run = [this](const MCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        const TResult<MEntity> Entity = ReadSpline(Editor, Arguments);
        ENGINE_RETURN_IF_ERROR(Entity);
        const int32 Count = Entity->GetComponent<FSplineComponent>().Points.Num();
        if (Count == 0)
        {
            return MakeError("The spline of '{}' has no points.", Entity->GetName());
        }
        const TResult<int32> Index = ReadIndex(Arguments, Count);
        ENGINE_RETURN_IF_ERROR(Index);
        FSplineEdits::RemovePoint(Editor, *Entity, *Index == IndexNone ? Count - 1 : *Index);
        return FCommandResult(FString::Format("The spline of '{}' has {}.", Entity->GetName(),
            FString::FormatCount(Count - 1, "point", "points")));
    };
    RegisterCommand(MoveTemp(Delete));
}
