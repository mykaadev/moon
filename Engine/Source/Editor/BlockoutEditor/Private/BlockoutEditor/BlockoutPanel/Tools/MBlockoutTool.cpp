#include "BlockoutEditor/BlockoutPanel/Tools/MBlockoutTool.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Authoring/Commands/Libraries/LWorldCommandsLibrary.h"
#include "Authoring/Transactions/Objects/MTransactions.h"
#include "Blockout/Components/CBlockoutMeshComponent.h"
#include "Blockout/Libraries/LBlockoutSolidsLibrary.h"
#include "BlockoutEditor/BlockoutPanel/Libraries/LBlockoutDraftsLibrary.h"
#include "BlockoutEditor/BlockoutPanel/Libraries/LBlockoutEditsLibrary.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "EditorFramework/Properties/Widgets/WPropertyGridWidget.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Objects/MUIScopes.h"
#include "UI/Types/FUIPanelDesc.h"
#include "World/Debug/Types/DebugTypes.h"
#include "World/Objects/MWorld.h"

/** How wide a frame the Inset button makes without a grid, in centimeters */
static constexpr float FirstInset = 20.0f;

MBlockoutTool::MBlockoutTool(IEditorContext& InEditor)
    : MEditorTool(InEditor), Editor(InEditor)
{
    FUIPanelDesc Panel(ToolId, "Blockout");
    Panel.Group = FUIPanelGroups::Scene;
    Panel.Icon = EUIIcon::Box;
    Panel.bMainSection = true;
    Panel.DefaultDock = EUIDock::Left;
    Panel.bDocksWhenOpened = true;
    Panel.DefaultSize = FVector2(340.0f, 560.0f);
    Panel.Draw = [this]()
    {
        Draw();
    };
    RegisterPanel(MoveTemp(Panel));
    RegisterCommands();

    // The Blockout module's own material has a grid of a meter
    const TResult<FAssetEntry> Grid =
        Editor.GetApplication().GetSubsystem<MAssetRegistry>().Resolve("Blockout/Materials/Blockout", FAssetsAssetTypes::Material);
    Data.Settings.Material = Grid.IsOk() ? Grid->Id : FAssetId();
}

void MBlockoutTool::Update()
{
    if (Editor.GetMode() != ModeId)
    {
        Data.Draft = FBlockoutDraft();
        Data.Hover = FBlockoutParts();
        Data.Next.Reset();
        if (Data.Action != EBlockoutAction::Select)
        {
            Data.Action = EBlockoutAction::Select;
        }
        return;
    }

    // Working on whole objects is what the gizmo is for, so then the button stays with the viewport
    const bool bOwn = Data.Action != EBlockoutAction::Select || Data.Part != EBlockoutPart::Object;
    if (bOwn && Editor.GetViewTool().IsEmpty())
    {
        Editor.SetViewTool(ToolId);
    }
    else if (!bOwn && Editor.GetViewTool() == ToolId)
    {
        Editor.SetViewTool(FName());
    }
}

bool MBlockoutTool::HandleViewInput(const FToolViewInput& Input)
{
    const bool bPressed = Input.bHeld && !Data.bWasHeld;
    Data.bWasHeld = Input.bHeld;
    LBlockoutEditsLibrary::UpdateSelection(Data, Editor);
    if (Editor.GetMode() != ModeId || Editor.GetViewTool() != ToolId || Editor.IsPlaying())
    {
        return false;
    }
    if (Data.Action == EBlockoutAction::Shape || Data.Action == EBlockoutAction::Outline)
    {
        return LBlockoutDraftsLibrary::HandleInput(Data, Editor, Input, bPressed);
    }
    if (Input.bOver && !Data.Selected.Faces.IsEmpty() && !Data.Drag.bOn)
    {
        // Over the picture, Delete takes the faces away, not their entity
        LUILibrary::HoldShortcut("Del");
        if (LUILibrary::IsShortcutPressed("Del"))
        {
            (void)Editor.RunCommand("blockout.deleteFaces");
            return true;
        }
    }
    return LBlockoutEditsLibrary::HandleInput(Data, Editor, Input, bPressed);
}

void MBlockoutTool::AddViewShapes(TArray<FDebugShape>& Out) const
{
    if (Editor.GetMode() == ModeId && !Editor.IsPlaying())
    {
        const FUIColors& Colors = LUILibrary::GetStyle().Colors;
        LBlockoutEditsLibrary::AddShapes(Data, Colors.Accent, Colors.Error, Out);
    }
}

void MBlockoutTool::Draw()
{
    if (Editor.IsPlaying())
    {
        LUILibrary::TextWrapped("Stop playing to build.", EUITone::Muted);
        return;
    }
    DrawForms();
    LUILibrary::Space();
    DrawParts();
    LUILibrary::Space();
    if (Data.Draft.Stage != EBlockoutStage::None)
    {
        FVector Middle;
        FVector Min;
        FVector Max;
        FBlockoutPanelData Shown = Data;
        Shown.Draft.Height = Shown.Draft.Height == 0.0f ? 1.0f : Shown.Draft.Height;
        LBlockoutSolidsLibrary::GetBounds(LBlockoutDraftsLibrary::MakeSolid(Shown, Middle), Min, Max);
        const FVector Size = (Max - Min) * 0.01f;
        LUILibrary::Text(Data.Draft.Stage == EBlockoutStage::Height
                ? FString::Format("{:.2f} x {:.2f} x {:.2f} m", Size.X, Size.Y, Data.Draft.Height == 0.0f ? 0.0f : Size.Z)
                : FString::Format("{:.2f} x {:.2f} m", Size.X, Size.Y));
    }
    if (Data.Action == EBlockoutAction::Shape && Data.Form.IsSet())
    {
        LUILibrary::TextInFont(Data.Form.GetStruct()->DisplayName, EUIFont::Strong);
        LUILibrary::TextWrapped(Data.Form.GetStruct()->Tooltip, EUITone::Muted);
    }
    LUILibrary::TextWrapped(GetHint(), EUITone::Accent);
}

void MBlockoutTool::DrawForms()
{
    LUILibrary::SectionLabel("Draw");
    const bool bShape = Data.Action == EBlockoutAction::Shape;
    const bool bOutline = Data.Action == EBlockoutAction::Outline;
    TArray<FUITool> Forms;
    TArray<const FKindType*> Types;
    for (const FKindEntry& Entry : LReflectionLibrary::GetKind<FBlockoutForm>().GetEntries())
    {
        const FStructInfo& Struct = *Entry.Type->Struct;
        TAnyOf<FBlockoutForm> Form;
        Form.SetType(*Entry.Type);
        Forms.Add(FUITool(Struct.DisplayName, Struct.Tooltip, Form.Get()->GetIcon(), bShape && Data.Form.GetStruct() == &Struct));
        Types.Add(Entry.Type);
    }
    Forms.Add(FUITool("Outline", "Any flat shape, corner by corner, pulled up: rooms, corridors and odd floors", "BlockoutEditor.Outline", bOutline));
    if (const int32 Pressed = LUILibrary::Tools("Blockout.Forms", Forms); Pressed != IndexNone)
    {
        const bool bForm = Types.IsValidIndex(Pressed);
        if (bForm)
        {
            SetForm(*Types[Pressed]);
        }
        const EBlockoutAction Action = bForm ? EBlockoutAction::Shape : EBlockoutAction::Outline;
        SetAction(Forms[Pressed].bOn ? EBlockoutAction::Select : Action);
    }
    LUILibrary::Space();
    LUILibrary::SectionLabel("Result");
    const FUITool Results[] = {
        FUITool("New", "Each shape becomes an entity of its own", EUIIcon::Plus, Data.Result == EBlockoutResult::New),
        FUITool("Join", "The shape becomes part of the mesh that it is drawn on, or else of the selected one", "BlockoutEditor.Join", Data.Result == EBlockoutResult::Join),
        FUITool("Cut", "The shape cuts a hole in every blockout mesh it reaches into: draw on a wall and push it in for a door", "BlockoutEditor.Cut",
            Data.Result == EBlockoutResult::Cut)};
    if (const int32 Pressed = LUILibrary::Tools("Blockout.Results", Results); Pressed != IndexNone)
    {
        Data.Result = static_cast<EBlockoutResult>(Pressed);
    }
    LUILibrary::Space();
    FPropertyGridContext Context;
    Context.Assets = &Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    Context.World = &Editor.GetShownWorld();
    if (Data.Form.IsSet() && !Data.Form.GetStruct()->Properties.IsEmpty() && !bOutline)
    {
        (void)WPropertyGridWidget::Draw("Blockout.Form", *Data.Form.GetStruct(), Data.Form.GetAddress(), Context);
    }
    (void)WPropertyGridWidget::Draw("Blockout.Settings", LReflectionLibrary::GetStruct<FBlockoutSettings>(), &Data.Settings, Context);
}

void MBlockoutTool::DrawParts()
{
    LUILibrary::SectionLabel("Change");
    const auto IsPart = [this](EBlockoutPart Part)
    {
        return Data.Action == EBlockoutAction::Select && Data.Part == Part;
    };
    const FUITool Parts[] = {
        FUITool("Object", "Selects whole meshes, to move them with the arrows", EUIIcon::Box, IsPart(EBlockoutPart::Object)),
        FUITool("Faces", "Selects and pulls the sides of a mesh", "BlockoutEditor.Faces",
            IsPart(EBlockoutPart::Face)),
        FUITool("Edges", "Selects and moves the edges of a mesh", "BlockoutEditor.Edges", IsPart(EBlockoutPart::Edge)),
        FUITool("Points", "Selects and moves the corners of a mesh", "BlockoutEditor.Points", IsPart(EBlockoutPart::Point))};
    if (const int32 Pressed = LUILibrary::Tools("Blockout.Parts", Parts); Pressed != IndexNone)
    {
        Data.Part = static_cast<EBlockoutPart>(Pressed);
        Data.Selected = FBlockoutParts();
        SetAction(EBlockoutAction::Select);
    }
    LUILibrary::Space();
    const FEntity Entity = LBlockoutEditsLibrary::FindSelected(Editor);
    const bool bFaces = !Data.Selected.Faces.IsEmpty();
    const bool bSlice = Data.Action == EBlockoutAction::Slice;
    int32 Meshes = 0;
    for (const FEntity Each : Editor.GetSelectedEntities())
    {
        Meshes += Each.HasComponent<CBlockoutMeshComponent>() ? 1 : 0;
    }
    TArray<FUITool> Changes;
    Changes.Add(FUITool("Slice", "Click a side of a mesh to cut all around it there, so that each half can move on its own", "BlockoutEditor.Slice", bSlice));
    TArray<FStringView> Ids = {""};
    const auto Command = [&Changes, &Ids](FUITool Tool, FStringView Id, bool bEnabled)
    {
        Tool.bEnabled = bEnabled;
        Changes.Add(MoveTemp(Tool));
        Ids.Add(Id);
    };
    Command(FUITool("Inset", "Puts a frame inside the selected faces, as wide as the grid", "BlockoutEditor.Inset"),
        "blockout.inset", bFaces);
    Command(FUITool("Delete Faces", "Takes the selected faces away (Del)", EUIIcon::Trash), "blockout.deleteFaces", bFaces);
    Command(FUITool("Set Material", "Gives the material above to the selected faces, or to the whole mesh", EUIIcon::Palette),
        "blockout.setMaterial", Entity.IsValid());
    Command(FUITool("Turn Inside Out", "Makes a room of a box, seen from inside, and back", EUIIcon::RefreshCw), "blockout.turnInsideOut",
        Entity.IsValid());
    Command(FUITool("Join Selected", "Makes one mesh of all selected blockout meshes", "BlockoutEditor.JoinSelected"),
        "blockout.combine", Meshes > 1);
    const int32 Pressed = LUILibrary::Tools("Blockout.Changes", Changes);
    if (Pressed == 0)
    {
        SetAction(bSlice ? EBlockoutAction::Select : EBlockoutAction::Slice);
    }
    else if (Pressed != IndexNone)
    {
        (void)Editor.RunCommand(Ids[Pressed]);
    }
    if (Entity.IsValid())
    {
        const FBlockoutSolid& Solid = Entity.GetComponent<CBlockoutMeshComponent>().Solid;
        FVector Min;
        FVector Max;
        LBlockoutSolidsLibrary::GetBounds(LBlockoutSolidsLibrary::Transform(Solid, Entity.ComputeWorldTransform()), Min, Max);
        const FVector Size = (Max - Min) * 0.01f;
        LUILibrary::Space();
        LUILibrary::Text(FString::Format("{}: {}, {:.2f} x {:.2f} x {:.2f} m", Entity.GetName(),
                      FString::FormatCount(Solid.Faces.Num(), "face", "faces"), Size.X, Size.Y, Size.Z),
            EUITone::Muted);
        if (!LBlockoutSolidsLibrary::IsClosed(Solid))
        {
            LUILibrary::TextWrapped("It has a hole, so Join and Cut may not work well on it.", EUITone::Warning);
        }
    }
}

FStringView MBlockoutTool::GetHint() const
{
    switch (Data.Action)
    {
    case EBlockoutAction::Shape:
        return Data.Draft.Stage == EBlockoutStage::Height ? "Move the mouse up or down for the height, and click."
                                                          : "Drag over the ground or any face for what it covers. Esc stops.";
    case EBlockoutAction::Outline:
        return Data.Draft.Stage == EBlockoutStage::Height ? "Move the mouse up or down for the height, and click."
                                                          : "Click each corner, then the first one again or Enter. Esc stops.";
    case EBlockoutAction::Slice: return "Click a side to cut there. Esc stops.";
    case EBlockoutAction::Select: break;
    }
    switch (Data.Part)
    {
    case EBlockoutPart::Object: return "Click a mesh to select it, and move it with the arrows.";
    case EBlockoutPart::Face: return "Drag a face to pull it. With Shift it pulls new faces out. Ctrl and a click selects more.";
    case EBlockoutPart::Edge:
    case EBlockoutPart::Point: break;
    }
    return "Drag to move it over the ground, with Shift up and down. Ctrl and a click selects more.";
}

void MBlockoutTool::SetAction(EBlockoutAction Action)
{
    Data.Action = Action;
    Data.Draft = FBlockoutDraft();
    Data.Next.Reset();
}

void MBlockoutTool::SetForm(const FKindType& Type)
{
    if (Data.Form.GetStruct() == Type.Struct)
    {
        return;
    }
    Data.Form.ChangeType(Type);
}

TArray<int32> MBlockoutTool::GetFaces(FEntity Entity) const
{
    if (Data.Selected.Entity == Entity && !Data.Selected.Faces.IsEmpty())
    {
        return Data.Selected.Faces;
    }
    TArray<int32> Faces;
    for (int32 Face = 0; Face < Entity.GetComponent<CBlockoutMeshComponent>().Solid.Faces.Num(); ++Face)
    {
        Faces.Add(Face);
    }
    return Faces;
}

/** Reads the number Name of Arguments; Default when left out */
static TResult<float> ReadNumber(const FCommandArguments& Arguments, FStringView Name, float Default)
{
    const FString* const Text = Arguments.FindArgument(Name);
    if (Text == nullptr)
    {
        return Default;
    }
    const TOptional<float> Number = Text->ToFloat();
    if (!Number.IsSet())
    {
        return MakeError("--{} takes a number, not '{}'.", Name, *Text);
    }
    return *Number;
}

/** Reads the three numbers Name of Arguments, such as 200,100,300; Default when left out */
static TResult<FVector> ReadVector(const FCommandArguments& Arguments, FStringView Name, const FVector& Default)
{
    const FString* const Text = Arguments.FindArgument(Name);
    if (Text == nullptr)
    {
        return Default;
    }
    const TArray<FString> Parts = Text->Split(",");
    FVector Value;
    for (int32 Axis = 0; Axis < 3; ++Axis)
    {
        const TOptional<float> Number = Parts.Num() == 3 ? Parts[Axis].TrimStartAndEnd().ToFloat() : TOptional<float>();
        if (!Number.IsSet())
        {
            return MakeError("--{} takes three numbers, such as 200,100,300, not '{}'.", Name, *Text);
        }
        Value[Axis] = *Number;
    }
    return Value;
}

void MBlockoutTool::RegisterCommands()
{
    const TFunction<bool()> CanEdit = [this]()
    {
        return !Editor.IsPlaying();
    };
    FCommandDesc Drawing("blockout.draw", "Draw a Blockout Shape");
    Drawing.Category = "Blockout";
    Drawing.Description = "Enters Blockout mode and has the left button draw a shape in the viewport.";
    Drawing.Inputs.Add(FCommandInput::MakeRequired("shape", "text", "A form such as Box, Ramp or Stairs, or Outline; None stops"));
    Drawing.Inputs.Add(FCommandInput::MakeOptional("result", "text", "New, Join or Cut; left out, as before"));
    Drawing.Inputs.Add(FCommandInput::MakeOptional("grid", "number", "The size of the grid, in centimeters"));
    Drawing.RunsWhen = "while the game is stopped";
    Drawing.CanRun = CanEdit;
    Drawing.Run = [this](const FCommandArguments& Arguments)
    {
        return StartDrawing(Arguments);
    };
    RegisterCommand(MoveTemp(Drawing));

    FCommandDesc Adding("blockout.add", "Add a Blockout Shape");
    Adding.Category = "Blockout";
    Adding.Description = "Adds a shape as an entity, or joins it to a blockout mesh or cuts it out of one.";
    Adding.Inputs.Add(FCommandInput::MakeRequired("shape", "text", "A form such as Box, Ramp or Stairs"));
    Adding.Inputs.Add(FCommandInput::MakeOptional("size", "text", "Its size in centimeters, such as 200,100,300"));
    Adding.Inputs.Add(FCommandInput::MakeOptional("at", "text", "Where the middle of its bottom is in the world, such as 0,0,100"));
    Adding.Inputs.Add(FCommandInput::MakeOptional("turn", "number", "How far it is turned around the up axis, in degrees"));
    Adding.Inputs.Add(FCommandInput::MakeOptional("join", "entity", "The blockout mesh it becomes part of"));
    Adding.Inputs.Add(FCommandInput::MakeOptional("cut", "entity", "The blockout mesh it is cut out of"));
    Adding.bUndoable = true;
    Adding.RunsWhen = "while the game is stopped";
    Adding.CanRun = CanEdit;
    Adding.Run = [this](const FCommandArguments& Arguments)
    {
        return AddShape(Arguments);
    };
    RegisterCommand(MoveTemp(Adding));

    FCommandDesc Combining("blockout.combine", "Join Blockout Meshes");
    Combining.Category = "Blockout";
    Combining.Description = "Makes one mesh of the selected blockout meshes, or cuts the others out of the one picked last.";
    Combining.Inputs.Add(FCommandInput::MakeOptional("cut", "bool", "True to cut instead"));
    Combining.bUndoable = true;
    Combining.RunsWhen = "while the game is stopped";
    Combining.CanRun = CanEdit;
    Combining.Run = [this](const FCommandArguments& Arguments)
    {
        return CombineMeshes(Arguments);
    };
    RegisterCommand(MoveTemp(Combining));
    RegisterFaceCommands();
}

void MBlockoutTool::RegisterFaceCommands()
{
    using FMesh = CBlockoutMeshComponent;
    using FFaces = TArray<int32>;
    RegisterFaceCommand("blockout.extrude", "Extrude Blockout Faces", "Pulls faces out along the way they face, with new faces along their sides.",
        FCommandInput::MakeOptional("distance", "number", "How far, in centimeters; below 0 inward, and the grid when left out"),
        [this](FMesh& Mesh, const FFaces& Faces, const FCommandArguments& Arguments) -> TResult<void>
        {
            const TResult<float> Distance = ReadNumber(Arguments, "distance", LMathLibrary::Max(Data.Settings.Grid, 1.0f));
            ENGINE_RETURN_IF_ERROR(Distance);
            LBlockoutSolidsLibrary::ExtrudeFaces(Mesh.Solid, Faces, LBlockoutSolidsLibrary::GetNormal(Mesh.Solid, Faces[0]) * *Distance);
            return {};
        });
    RegisterFaceCommand("blockout.inset", "Inset Blockout Faces", "Puts a frame of new faces inside flat faces, which shrink.",
        FCommandInput::MakeOptional("width", "number", "How wide the frame is, in centimeters; the grid when left out"),
        [this](FMesh& Mesh, const FFaces& Faces, const FCommandArguments& Arguments) -> TResult<void>
        {
            const TResult<float> Width = ReadNumber(Arguments, "width", Data.Settings.Grid > 0.0f ? Data.Settings.Grid : FirstInset);
            ENGINE_RETURN_IF_ERROR(Width);
            if (!LBlockoutSolidsLibrary::InsetFaces(Mesh.Solid, Faces, *Width))
            {
                return MakeError("The faces are too small for a frame {:.0f} cm wide. A smaller grid makes a narrower one.", *Width);
            }
            return {};
        });
    RegisterFaceCommand("blockout.deleteFaces", "Delete Blockout Faces", "Takes faces of a blockout mesh away, which leaves a hole.", {},
        [this](FMesh& Mesh, const FFaces& Faces, const FCommandArguments&) -> TResult<void>
        {
            if (Faces.Num() == Mesh.Solid.Faces.Num())
            {
                return MakeError("That would take every face away. Delete the entity instead.");
            }
            LBlockoutSolidsLibrary::DeleteFaces(Mesh.Solid, Faces);
            Data.Selected = FBlockoutParts();
            return {};
        });
    RegisterFaceCommand("blockout.turnInsideOut", "Turn a Blockout Mesh Inside Out", "Turns every face of a blockout mesh around.", {},
        [](FMesh& Mesh, const FFaces&, const FCommandArguments&) -> TResult<void>
        {
            LBlockoutSolidsLibrary::TurnInsideOut(Mesh.Solid);
            return {};
        });
    RegisterFaceCommand("blockout.setMaterial", "Set the Blockout Material", "Gives a material to faces, or to a whole blockout mesh.",
        FCommandInput::MakeOptional("material", "asset", "The material; that of the panel when left out"),
        [this](FMesh& Mesh, const FFaces& Faces, const FCommandArguments& Arguments) -> TResult<void>
        {
            FAssetId Material = Data.Settings.Material;
            if (const FString* const Name = Arguments.FindArgument("material"))
            {
                const TResult<FAssetEntry> Asset =
                    Editor.GetApplication().GetSubsystem<MAssetRegistry>().Resolve(*Name, FAssetsAssetTypes::Material);
                ENGINE_RETURN_IF_ERROR(Asset);
                Material = Asset->Id;
            }
            const bool bWhole = Faces.Num() == Mesh.Solid.Faces.Num();
            Mesh.Material = bWhole ? Material : Mesh.Material;
            for (const int32 Face : Faces)
            {
                Mesh.Solid.Faces[Face].Material = Material == Mesh.Material ? FAssetId() : Material;
            }
            return {};
        });
}

void MBlockoutTool::RegisterFaceCommand(FStringView Id, FStringView Title, FStringView Description, TOptional<FCommandInput> Input,
    TFunction<TResult<void>(CBlockoutMeshComponent& Mesh, const TArray<int32>& Faces, const FCommandArguments& Arguments)> Change)
{
    FCommandDesc Desc(Id, Title);
    Desc.Category = "Blockout";
    Desc.Description = FString(Description);
    Desc.Inputs.Add(FCommandInput::MakeOptional("entity", "entity", "The mesh; the selected one when left out"));
    Desc.Inputs.Add(FCommandInput::MakeOptional("facing", "text", "Works on the faces that face this way, such as 0,0,1; the selected ones when left out"));
    if (Input.IsSet())
    {
        Desc.Inputs.Add(*Input);
    }
    Desc.bUndoable = true;
    Desc.RunsWhen = "while the game is stopped";
    Desc.CanRun = [this]()
    {
        return !Editor.IsPlaying();
    };
    Desc.Run = [this, Title = FString(Title), Change = MoveTemp(Change)](const FCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        FEntity Entity = LBlockoutEditsLibrary::FindSelected(Editor);
        if (Arguments.FindArgument("entity") != nullptr)
        {
            const TResult<FEntity> Named = LWorldCommandsLibrary::FindEntity(Editor.GetShownWorld(), Arguments.GetArgument("entity"));
            ENGINE_RETURN_IF_ERROR(Named);
            Entity = *Named;
        }
        if (!Entity.IsValid() || !Entity.HasComponent<CBlockoutMeshComponent>())
        {
            return MakeError("Select an entity with a Blockout Mesh first.");
        }
        TArray<int32> Faces = GetFaces(Entity);
        if (Arguments.FindArgument("facing") != nullptr)
        {
            const TResult<FVector> Facing = ReadVector(Arguments, "facing", FVector::Up());
            ENGINE_RETURN_IF_ERROR(Facing);
            const FBlockoutSolid& Solid = Entity.GetComponent<CBlockoutMeshComponent>().Solid;
            Faces.Clear();
            for (int32 Face = 0; Face < Solid.Faces.Num(); ++Face)
            {
                if (FVector::DotProduct(LBlockoutSolidsLibrary::GetNormal(Solid, Face), Facing->GetSafeNormal()) > 0.999f)
                {
                    Faces.Add(Face);
                }
            }
        }
        if (Faces.IsEmpty())
        {
            return MakeError("No face of '{}' faces that way.", Entity.GetName());
        }

        // On a copy first, so what fails changes nothing
        CBlockoutMeshComponent Mesh = Entity.GetComponent<CBlockoutMeshComponent>();
        const TResult<void> Changed = Change(Mesh, Faces, Arguments);
        ENGINE_RETURN_IF_ERROR(Changed);
        LBlockoutEditsLibrary::Change(Editor, Entity, Title, [&Mesh](CBlockoutMeshComponent& Each)
        {
            Each = Mesh;
        });
        return FCommandResult(FString::Format(
            "'{}' has {}.", Entity.GetName(), FString::FormatCount(Mesh.Solid.Faces.Num(), "face", "faces")));
    };
    RegisterCommand(MoveTemp(Desc));
}

TResult<FCommandResult> MBlockoutTool::StartDrawing(const FCommandArguments& Arguments)
{
    const FString Shape = Arguments.GetArgument("shape");
    const TResult<float> Grid = ReadNumber(Arguments, "grid", Data.Settings.Grid);
    ENGINE_RETURN_IF_ERROR(Grid);
    EBlockoutResult Result = Data.Result;
    if (const FString* const Name = Arguments.FindArgument("result"))
    {
        const FString Lower = Name->ToLower();
        if (Lower != "new" && Lower != "join" && Lower != "cut")
        {
            return MakeError("--result takes New, Join or Cut, not '{}'.", *Name);
        }
        Result = Lower == "new" ? EBlockoutResult::New : Lower == "join" ? EBlockoutResult::Join : EBlockoutResult::Cut;
    }
    EBlockoutAction Action = EBlockoutAction::Shape;
    if (Shape.ToLower() == "none")
    {
        Action = EBlockoutAction::Select;
    }
    else if (Shape.ToLower() == "outline")
    {
        Action = EBlockoutAction::Outline;
    }
    else
    {
        const FKindEntry* const Entry = LReflectionLibrary::GetKind<FBlockoutForm>().Find(Shape);
        if (Entry == nullptr)
        {
            return MakeError("There is no blockout form '{}'.", Shape);
        }
        SetForm(*Entry->Type);
    }
    Data.Settings.Grid = LMathLibrary::Max(*Grid, 0.0f);
    Data.Result = Result;
    Editor.SetMode(ModeId);
    SetAction(Action);
    return FCommandResult(Action == EBlockoutAction::Select ? FString("The left button selects.") : FString::Format("The left button draws: {}.", Shape));
}

TResult<FCommandResult> MBlockoutTool::AddShape(const FCommandArguments& Arguments)
{
    const FString Shape = Arguments.GetArgument("shape");
    const FKindEntry* const Entry = LReflectionLibrary::GetKind<FBlockoutForm>().Find(Shape);
    if (Entry == nullptr)
    {
        return MakeError("There is no blockout form '{}'.", Shape);
    }
    const TResult<FVector> Size = ReadVector(Arguments, "size", FVector(100.0f, 100.0f, 100.0f));
    ENGINE_RETURN_IF_ERROR(Size);
    const TResult<FVector> At = ReadVector(Arguments, "at", FVector());
    ENGINE_RETURN_IF_ERROR(At);
    const TResult<float> Turn = ReadNumber(Arguments, "turn", 0.0f);
    ENGINE_RETURN_IF_ERROR(Turn);
    if (Size->X <= 0.0f || Size->Y <= 0.0f || Size->Z <= 0.0f)
    {
        return MakeError("--size takes numbers above 0.");
    }
    TAnyOf<FBlockoutForm> Form = Data.Form;
    if (Form.GetStruct() != Entry->Type->Struct)
    {
        Form.SetType(*Entry->Type);
    }
    const FBlockoutSolid Solid = Form.Get()->Make(*Size);
    const FTransform Place(*At, FQuat::FromAxisAngle(FVector::Up(), LMathLibrary::DegreesToRadians(*Turn)), FVector::One());
    for (const FStringView Way : {FStringView("join"), FStringView("cut")})
    {
        if (Arguments.FindArgument(Way) == nullptr)
        {
            continue;
        }
        const TResult<FEntity> Named = LWorldCommandsLibrary::FindEntity(Editor.GetShownWorld(), Arguments.GetArgument(Way));
        ENGINE_RETURN_IF_ERROR(Named);
        const FEntity Entity = *Named;
        if (!Entity.HasComponent<CBlockoutMeshComponent>())
        {
            return MakeError("'{}' has no Blockout Mesh.", Entity.GetName());
        }
        const FString Name(Entity.GetName());
        MTransactions& Transactions = Editor.GetTransactions();
        Transactions.Begin(FString::Format("{} {}", Way == "join" ? "Join" : "Cut", Entry->Type->Struct->DisplayName), EChangeSource::Editor);
        const bool bChanged = LBlockoutEditsLibrary::Combine(Editor, Entity, LBlockoutSolidsLibrary::Transform(Solid, Place), Data.Settings.Material,
            Way == "join" ? EBlockoutCombine::Join : EBlockoutCombine::Cut);
        if (!bChanged)
        {
            (void)Transactions.Cancel();
            return MakeError("The shape does not reach into '{}'.", Name);
        }
        Transactions.End();
        return FCommandResult(FString::Format("Changed '{}'.", Name));
    }
    const TResult<FEntity> Made = LBlockoutEditsLibrary::Add(Editor, Entry->Type->Struct->DisplayName, Solid, Place, Data.Settings.Material);
    ENGINE_RETURN_IF_ERROR(Made);
    return FCommandResult(FString::Format("Added '{}'.", Made->GetName()));
}

TResult<FCommandResult> MBlockoutTool::CombineMeshes(const FCommandArguments& Arguments)
{
    const FEntity Main = LBlockoutEditsLibrary::FindSelected(Editor);
    TArray<FEntity> Others;
    for (const FEntity Entity : Editor.GetSelectedEntities())
    {
        if (Entity != Main && Entity.HasComponent<CBlockoutMeshComponent>())
        {
            Others.Add(Entity);
        }
    }
    if (!Main.IsValid() || Others.IsEmpty())
    {
        return MakeError("Select two or more blockout meshes first.");
    }
    const bool bCut = Arguments.IsOn("cut");
    MTransactions& Transactions = Editor.GetTransactions();
    Transactions.Begin(bCut ? "Cut Blockout Meshes" : "Join Blockout Meshes", EChangeSource::Editor);
    for (const FEntity Other : Others)
    {
        const CBlockoutMeshComponent Mesh = Other.GetComponent<CBlockoutMeshComponent>();
        (void)LBlockoutEditsLibrary::Combine(Editor, Main, LBlockoutSolidsLibrary::Transform(Mesh.Solid, Other.ComputeWorldTransform()), Mesh.Material,
            bCut ? EBlockoutCombine::Cut : EBlockoutCombine::Join);
        FCommandArguments Deleting;
        Deleting.SetArgument("entity", LWorldCommandsLibrary::GetReference(Other));
        (void)Editor.RunCommand("entity.delete", Deleting);
        if (!Main.IsValid())
        {
            break;
        }
    }
    Transactions.End();
    if (!Main.IsValid())
    {
        return FCommandResult("Nothing was left of the mesh.");
    }
    Editor.Select(Main);
    return FCommandResult(FString::Format("'{}' has {}.", Main.GetName(),
        FString::FormatCount(Main.GetComponent<CBlockoutMeshComponent>().Solid.Faces.Num(), "face", "faces")));
}
