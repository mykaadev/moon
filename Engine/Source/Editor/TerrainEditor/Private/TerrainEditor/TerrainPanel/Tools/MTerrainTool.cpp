#include "TerrainEditor/TerrainPanel/Tools/MTerrainTool.h"

#include "Application/Objects/MApplication.h"
#include "Authoring/Commands/Libraries/LWorldCommandsLibrary.h"
#include "Authoring/Transactions/Objects/MTransactions.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "Terrain/Components/CTerrainComponent.h"
#include "Terrain/Libraries/LTerrainBrushesLibrary.h"
#include "Terrain/Libraries/LTerrainSurfaceLibrary.h"
#include "Terrain/Subsystems/STerrainSubsystem.h"
#include "TerrainEditor/TerrainPanel/Libraries/LTerrainStrokesLibrary.h"
#include "TerrainEditor/TerrainPieces/Libraries/LTerrainPiecesLibrary.h"
#include "TerrainEditor/TerrainPieces/Registries/MTerrainPieceRegistry.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Types/FUIPanelDesc.h"
#include "World/Debug/Types/DebugTypes.h"
#include "World/Objects/MWorld.h"

/** How long terrain.stroke works for each step along its way, in seconds */
static constexpr float StrokeStep = 1.0f / 30.0f;

MTerrainTool::MTerrainTool(IEditorContext& InEditor)
    : MEditorTool(InEditor), Editor(InEditor), Widget(InEditor, Data, *this)
{
    FUIPanelDesc Panel(ToolId, "Terrain");
    Panel.Group = FUIPanelGroups::Scene;
    Panel.Icon = EUIIcon::Map;
    Panel.bMainSection = true;
    Panel.DefaultDock = EUIDock::Left;
    Panel.bDocksWhenOpened = true;
    Panel.DefaultSize = FVector2(340.0f, 560.0f);
    Panel.Draw = [this]()
    {
        Widget.Draw();
    };
    RegisterPanel(MoveTemp(Panel));
    RegisterCommands();
}

void MTerrainTool::Update()
{
    // In the mode, the left button works the brush unless another tool has it
    if (Editor.GetMode() == ModeId && Data.Section != ETerrainSection::Pieces && Editor.GetViewTool().IsEmpty())
    {
        LTerrainStrokesLibrary::SetOn(Data, Editor, true);
    }
    if (!Data.New.IsValid())
    {
        return;
    }
    const STerrainSubsystem* const Terrains = Data.New.GetWorld()->FindSubsystem<STerrainSubsystem>();
    if (Editor.GetSelection() != Data.New)
    {
        Data.New = FEntity();
    }
    else if (Terrains != nullptr && Terrains->FindGround(Data.New).IsValid() && !Terrains->IsLoading())
    {
        (void)Editor.RunCommand("view.focus");
        Data.New = FEntity();
    }
}

bool MTerrainTool::HandleViewInput(const FToolViewInput& Input)
{
    return LTerrainStrokesLibrary::HandleInput(Data, Editor, Input);
}

void MTerrainTool::AddViewShapes(TArray<FDebugShape>& Out) const
{
    LTerrainStrokesLibrary::AddShapes(Data, LUILibrary::GetStyle().Colors.Accent, Out);
    if (Editor.GetMode() == ModeId && Data.Section == ETerrainSection::Pieces)
    {
        LTerrainPiecesLibrary::AddOutlines(Editor.GetSelection(), LUILibrary::GetStyle().Colors.Accent, Out);
    }
}

bool MTerrainTool::FindBounds(FEntity Entity, FVector& OutMin, FVector& OutMax) const
{
    // Around the lines that show it, as far as they go
    TArray<FDebugShape> Lines;
    LTerrainPiecesLibrary::AddOutlines(Entity, FColor::White(), Lines);
    if (Lines.IsEmpty())
    {
        return false;
    }
    OutMin = Lines[0].From;
    OutMax = Lines[0].From;
    for (const FDebugShape& Line : Lines)
    {
        OutMin = FVector::Min(OutMin, FVector::Min(Line.From, Line.To));
        OutMax = FVector::Max(OutMax, FVector::Max(Line.From, Line.To));
    }
    return true;
}

FEntity MTerrainTool::FindPainted() const
{
    FEntity Terrain = LTerrainPiecesLibrary::FindTerrain(Editor.GetSelection());
    int32 Count = 0;
    FEntity Only;
    Editor.GetShownWorld().Each<CTerrainComponent>([&Count, &Only](FEntity Entity, const CTerrainComponent&)
    {
        ++Count;
        Only = Entity;
    });
    return !Terrain.IsValid() && Count == 1 ? Only : Terrain;
}

void MTerrainTool::RegisterCommands()
{
    RegisterPieceCommands();
    FCommandDesc Sculpt("terrain.sculpt", "Sculpt Terrain");
    Sculpt.Category = "Terrain";
    Sculpt.Description = "Turns the brushes of Terrain mode on, or ends the mode: while they are on, the left button sculpts.";
    Sculpt.Inputs.Add(FCommandInput::MakeOptional("on", "bool", "True or false; left out, it switches"));
    Sculpt.Run = [this](const FCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        const bool bOn = Arguments.FindArgument("on") != nullptr ? Arguments.IsOn("on") : !LTerrainStrokesLibrary::IsOn(Editor);
        if (bOn)
        {
            Data.Section = Data.Section == ETerrainSection::Pieces ? ETerrainSection::Sculpt : Data.Section;
            LTerrainStrokesLibrary::SetOn(Data, Editor, true);
        }
        else
        {
            Editor.SetMode(FName());
        }
        return FCommandResult(bOn ? "The left button sculpts the terrain." : "The left button selects.");
    };
    RegisterCommand(MoveTemp(Sculpt));

    FCommandDesc Brush("terrain.brush", "Set the Terrain Brush");
    Brush.Category = "Terrain";
    Brush.Description = "Sets the brush that sculpts terrain; what is left out stays as it is.";
    Brush.Inputs.Add(
        FCommandInput::MakeOptional("kind", "text", "Raise, Lower, Smooth, Flatten, Noise, Erase, Paint or Unpaint"));
    Brush.Inputs.Add(FCommandInput::MakeOptional("radius", "number", "How far it reaches, in centimeters"));
    Brush.Inputs.Add(FCommandInput::MakeOptional("strength", "number", "How hard it works, from 0 to 1"));
    Brush.Inputs.Add(FCommandInput::MakeOptional("falloff", "number", "The share of the radius that fades, from 0 to 1"));
    Brush.Inputs.Add(FCommandInput::MakeOptional("bumps", "number", "How large the bumps of Noise are, in centimeters"));
    Brush.Inputs.Add(
        FCommandInput::MakeOptional("along-ground", "bool", "True pushes the way the ground faces, false up and down"));
    Brush.Inputs.Add(FCommandInput::MakeOptional("surface", "number", "The surface that Paint uses, counted from 1"));
    Brush.Inputs.Add(FCommandInput::MakeOptional("flattest", "number", "Paint works only on steeper ground, in degrees"));
    Brush.Inputs.Add(FCommandInput::MakeOptional("steepest", "number", "Paint works only on flatter ground, in degrees"));
    Brush.Run = [this](const FCommandArguments& Arguments)
    {
        return SetBrush(Arguments);
    };
    RegisterCommand(MoveTemp(Brush));

    FCommandDesc Stroke("terrain.stroke", "Make a Terrain Stroke");
    Stroke.Category = "Terrain";
    Stroke.Description = "Works the terrain brush on the ground along a line seen from above, as one step to undo.";
    Stroke.Inputs.Add(FCommandInput::MakeRequired("entity", "entity", "The terrain's name or #number"));
    Stroke.Inputs.Add(FCommandInput::MakeRequired("from", "text", "Where it starts in the terrain's space, such as 0,500"));
    Stroke.Inputs.Add(FCommandInput::MakeOptional("to", "text", "Where it ends; left out, it stays where it starts"));
    Stroke.Inputs.Add(FCommandInput::MakeOptional("time", "number", "How long it works, in seconds; 1 when left out"));
    Stroke.bUndoable = true;
    Stroke.RunsWhen = "while the game is stopped";
    Stroke.CanRun = [this]()
    {
        return !Editor.IsPlaying();
    };
    Stroke.Run = [this](const FCommandArguments& Arguments)
    {
        return MakeStroke(Arguments);
    };
    RegisterCommand(MoveTemp(Stroke));
}

/** Reads the number Name of Arguments into Value, when it was given, kept from Min to Max */
static TResult<void> ReadNumber(
    const FCommandArguments& Arguments, FStringView Name, float Min, float Max, float& Value)
{
    if (const FString* const Text = Arguments.FindArgument(Name))
    {
        const TOptional<float> Number = Text->ToFloat();
        if (!Number.IsSet())
        {
            return MakeError("--{} takes a number, not '{}'.", Name, *Text);
        }
        Value = LMathLibrary::Clamp(*Number, Min, Max);
    }
    return {};
}

/** The two numbers of Text, such as "0,500" */
static TResult<FVector2> ReadPlace(FStringView Text)
{
    const TArray<FString> Parts = FString(Text).Split(",", true);
    const TOptional<float> X = Parts.Num() == 2 ? Parts[0].ToFloat() : TOptional<float>();
    const TOptional<float> Y = Parts.Num() == 2 ? Parts[1].ToFloat() : TOptional<float>();
    if (!X.IsSet() || !Y.IsSet())
    {
        return MakeError("A place is two numbers, such as 0,500, not '{}'.", Text);
    }
    return FVector2(*X, *Y);
}

void MTerrainTool::RegisterPieceCommands()
{
    const TFunction<bool()> CanEdit = [this]()
    {
        return !Editor.IsPlaying();
    };
    FCommandDesc Create("terrain.create", "Make a Terrain");
    Create.Category = "Terrain";
    Create.Description = "Adds a flat terrain with the plain surfaces Grass, Rock, Sand and Dirt.";
    Create.Inputs.Add(FCommandInput::MakeOptional("name", "text", "Its name; Terrain when left out"));
    Create.Inputs.Add(FCommandInput::MakeOptional("size", "number", "How long each side is, in centimeters; 50000 when left out"));
    Create.Inputs.Add(FCommandInput::MakeOptional("points", "number", "How many points it has along a side; 513 when left out"));
    Create.bUndoable = true;
    Create.RunsWhen = "while the game is stopped";
    Create.CanRun = CanEdit;
    Create.Run = [this](const FCommandArguments& Arguments)
    {
        return CreateTerrain(Arguments);
    };
    RegisterCommand(MoveTemp(Create));

    FString Kinds;
    for (const FTerrainPieceDesc& Piece : Editor.GetApplication().GetRegistries().GetRegistry<MTerrainPieceRegistry>().GetAll())
    {
        Kinds += Kinds.IsEmpty() ? FString(Piece.Id.GetText()) : FString::Format(", {}", Piece.Id.GetText());
    }
    FCommandDesc Add("terrain.add", "Add to Terrain");
    Add.Category = "Terrain";
    Add.Description = "Puts a piece on a terrain. The points of one along a line are drawn in the viewport, or added with "
                      "spline.addPoint.";
    Add.Inputs.Add(FCommandInput::MakeRequired("piece", "text", FString::Format("One of {}", Kinds)));
    Add.Inputs.Add(FCommandInput::MakeOptional("at", "text",
        "Where it goes in the terrain's space, seen from above, such as 0,500; left out, the next click in the viewport "
        "says it"));
    Add.Inputs.Add(FCommandInput::MakeOptional("terrain", "entity", "The terrain; left out, the selected or only one"));
    Add.bUndoable = true;
    Add.RunsWhen = "while the game is stopped";
    Add.CanRun = CanEdit;
    Add.Run = [this](const FCommandArguments& Arguments)
    {
        return AddPiece(Arguments);
    };
    RegisterCommand(MoveTemp(Add));
}

TResult<FCommandResult> MTerrainTool::SetBrush(const FCommandArguments& Arguments)
{
    FTerrainBrush Brush = Data.Brush;
    if (const FString* const Kind = Arguments.FindArgument("kind"))
    {
        const TOptional<ETerrainBrush> Found = LTerrainBrushesLibrary::FindKind(*Kind);
        if (!Found.IsSet())
        {
            return MakeError("There is no brush '{}'. There are Raise, Lower, Smooth, Flatten, Noise, Erase, Paint and "
                             "Unpaint.",
                *Kind);
        }
        Brush.Kind = *Found;
    }
    ENGINE_RETURN_IF_ERROR(ReadNumber(Arguments, "radius", 1.0f, 1.0e6f, Brush.Radius));
    ENGINE_RETURN_IF_ERROR(ReadNumber(Arguments, "strength", 0.0f, 1.0f, Brush.Strength));
    ENGINE_RETURN_IF_ERROR(ReadNumber(Arguments, "falloff", 0.0f, 1.0f, Brush.Falloff));
    ENGINE_RETURN_IF_ERROR(ReadNumber(Arguments, "bumps", 1.0f, 1.0e6f, Brush.NoiseScale));
    ENGINE_RETURN_IF_ERROR(ReadNumber(Arguments, "flattest", 0.0f, 90.0f, Brush.Slope.X));
    ENGINE_RETURN_IF_ERROR(ReadNumber(Arguments, "steepest", 0.0f, 90.0f, Brush.Slope.Y));
    float Surface = static_cast<float>(Brush.Surface + 1);
    ENGINE_RETURN_IF_ERROR(
        ReadNumber(Arguments, "surface", 1.0f, static_cast<float>(FMeshMaterial::MaxLayers), Surface));
    Brush.Surface = LMathLibrary::RoundToInt(Surface) - 1;
    if (Arguments.FindArgument("along-ground") != nullptr)
    {
        Brush.Push = Arguments.IsOn("along-ground") ? ETerrainPush::Normal : ETerrainPush::Up;
    }
    Data.Brush = Brush;
    const bool bPaint = Brush.Kind == ETerrainBrush::Paint || Brush.Kind == ETerrainBrush::Unpaint;
    Data.Section = bPaint ? ETerrainSection::Paint : ETerrainSection::Sculpt;
    return FCommandResult(FString::Format("The brush is {}, {} cm wide on each side.",
        LTerrainBrushesLibrary::GetName(Brush.Kind), Brush.Radius));
}

TResult<FCommandResult> MTerrainTool::MakeStroke(const FCommandArguments& Arguments)
{
    const TResult<FEntity> Entity = LWorldCommandsLibrary::FindEntity(Editor.GetShownWorld(), Arguments.GetArgument("entity"));
    ENGINE_RETURN_IF_ERROR(Entity);
    if (!Entity->HasComponent<CTerrainComponent>())
    {
        return MakeError("'{}' has no Terrain component.", Entity->GetName());
    }
    const TResult<FVector2> From = ReadPlace(Arguments.GetArgument("from"));
    ENGINE_RETURN_IF_ERROR(From);
    const TResult<FVector2> To = ReadPlace(Arguments.GetArgumentOr("to", Arguments.GetArgument("from")));
    ENGINE_RETURN_IF_ERROR(To);
    float Time = 1.0f;
    ENGINE_RETURN_IF_ERROR(ReadNumber(Arguments, "time", 0.0f, 600.0f, Time));
    LTerrainStrokesLibrary::End(Data, Editor);
    const TResult<FTerrainGround> Ground = LTerrainStrokesLibrary::GetSculpts(Editor).GetGround(Entity->GetComponent<CTerrainComponent>());
    ENGINE_RETURN_IF_ERROR(Ground);
    FTerrainSpot Spot;
    Spot.Terrain = *Entity;
    Spot.Point = FVector(From->X, From->Y, LTerrainSurfaceLibrary::SampleHeight(*Ground, *From));
    ENGINE_RETURN_IF_ERROR(LTerrainStrokesLibrary::Begin(Data, Editor, Spot));

    // The brush follows the ground, as the mouse does
    const int32 Steps = LMathLibrary::Max(static_cast<int32>(LMathLibrary::Round(Time / StrokeStep)), 1);
    for (int32 Step = 1; Step <= Steps; ++Step)
    {
        const FVector2 Place = *From + (*To - *From) * (static_cast<float>(Step) / static_cast<float>(Steps));
        const FVector Point = FVector(Place.X, Place.Y, LTerrainSurfaceLibrary::SampleHeight(Data.Stroke.Ground, Place));
        LTerrainStrokesLibrary::Continue(Data, Editor, Data.Brush, Point, Time / static_cast<float>(Steps));
    }
    LTerrainStrokesLibrary::End(Data, Editor);
    return FCommandResult(FString::Format("{} '{}'.", LTerrainBrushesLibrary::GetName(Data.Brush.Kind), Entity->GetName()));
}

TResult<FCommandResult> MTerrainTool::CreateTerrain(const FCommandArguments& Arguments)
{
    CTerrainComponent Terrain;
    float Size = 50000.0f;
    float Points = 513.0f;
    ENGINE_RETURN_IF_ERROR(ReadNumber(Arguments, "size", 100.0f, 1.0e7f, Size));
    ENGINE_RETURN_IF_ERROR(ReadNumber(Arguments, "points", 5.0f, 4097.0f, Points));
    Terrain.Size = FVector2(Size, Size);
    Terrain.Resolution = static_cast<int32>(Points);
    const auto AddLayer = [&Terrain](FStringView Name, FColor Color, float Roughness)
    {
        FMaterialLayer& Layer = Terrain.Layers.Emplace();
        Layer.Name = FString(Name);
        Layer.Color = Color;
        Layer.Roughness = Roughness;
    };
    AddLayer("Grass", FColor(94, 118, 58), 0.95f);
    AddLayer("Rock", FColor(122, 116, 108), 0.85f);
    AddLayer("Sand", FColor(200, 182, 138), 0.95f);
    AddLayer("Dirt", FColor(112, 86, 62), 0.95f);
    MTransactions& Transactions = Editor.GetTransactions();
    Transactions.Begin("Make a Terrain", EChangeSource::Editor);
    FCommandArguments Creation;
    Creation.SetArgument("name", Arguments.GetArgumentOr("name", "Terrain"));
    Creation.SetArgument("location", "[0, 0, 0]");
    const TOptional<FCommandResult> Made = Editor.RunCommand("entity.create", Creation);
    const FEntity Entity = Made.IsSet() ? LWorldCommandsLibrary::GetResultEntity(Editor.GetShownWorld(), *Made) : FEntity();
    if (!Entity.IsValid())
    {
        (void)Transactions.Cancel();
        return MakeError("No entity can be made for the terrain.");
    }
    Entity.AddComponent(Terrain);
    Transactions.End();
    Editor.Select(Entity);
    return FCommandResult(FString::Format("Made '{}'.", Entity.GetName()), Entity.GetNumber());
}

TResult<FCommandResult> MTerrainTool::AddPiece(const FCommandArguments& Arguments)
{
    const FString Name = Arguments.GetArgument("piece");
    const FTerrainPieceDesc* Desc = nullptr;
    for (const FTerrainPieceDesc& Piece : Editor.GetApplication().GetRegistries().GetRegistry<MTerrainPieceRegistry>().GetAll())
    {
        if (Piece.Id.GetText().Equals(Name, ECaseSensitivity::Insensitive))
        {
            Desc = &Piece;
        }
    }
    if (Desc == nullptr)
    {
        return MakeError("There is no piece '{}' for a terrain. The help of terrain.add lists them.", Name);
    }
    FEntity Terrain = FindPainted();
    if (const FString* const Reference = Arguments.FindArgument("terrain"))
    {
        const TResult<FEntity> Named = LWorldCommandsLibrary::FindEntity(Editor.GetShownWorld(), *Reference);
        ENGINE_RETURN_IF_ERROR(Named);
        Terrain = LTerrainPiecesLibrary::FindTerrain(*Named);
    }
    if (!Terrain.IsValid())
    {
        return MakeError("Name the terrain, or make one with terrain.create.");
    }
    if (Arguments.FindArgument("at") == nullptr)
    {
        LTerrainStrokesLibrary::SetOn(Data, Editor, true);
        Data.Section = ETerrainSection::Pieces;
        Data.Piece = Desc->Id;
        return FCommandResult(FString::Format("The next click on the ground places the {}.", Desc->Name));
    }
    const TResult<FVector2> Place = ReadPlace(Arguments.GetArgument("at"));
    ENGINE_RETURN_IF_ERROR(Place);
    const TOptional<FTerrainSpot> Spot = LTerrainPiecesLibrary::FindSpot(Terrain, *Place);
    if (!Spot.IsSet())
    {
        return MakeError("The ground of '{}' is not made yet.", Terrain.GetName());
    }
    const TResult<FEntity> Placed = LTerrainPiecesLibrary::Place(Editor, *Desc, *Spot);
    ENGINE_RETURN_IF_ERROR(Placed);
    return FCommandResult(FString::Format("Added '{}'.", Placed->GetName()), Placed->GetNumber());
}
