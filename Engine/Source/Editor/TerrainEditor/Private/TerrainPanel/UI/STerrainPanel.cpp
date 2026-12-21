#include "TerrainPanel/UI/STerrainPanel.h"

#include "Commands/Library/FWorldCommands.h"
#include "Commands/MCommandArguments.h"
#include "Debug/DebugTypes.h"
#include "EditorContext/MEditorContext.h"
#include "Terrain/Components/TerrainComponents.h"
#include "Terrain/Library/FTerrainBrushes.h"
#include "Terrain/Library/FTerrainSurface.h"
#include "Terrain/MTerrainSculpts.h"
#include "TerrainPanel/Library/FTerrainStrokes.h"
#include "UI/Data/FUIPanelDesc.h"
#include "UI/Widgets/SUI.h"
#include "World/MWorld.h"

/** The smallest and the largest brush of the slider, in centimeters */
static constexpr float SmallestBrush = 50.0f;
static constexpr float LargestBrush = 10000.0f;

/** How long terrain.stroke works for each step along its way, in seconds */
static constexpr float StrokeStep = 1.0f / 30.0f;

STerrainPanel::STerrainPanel(MEditorContext& InEditor)
    : MEditorTool(InEditor), Editor(InEditor)
{
    FUIPanelDesc Panel(ToolId, "Terrain");
    Panel.Group = FUIPanelGroups::Scene;
    Panel.Icon = EUIIcon::Map;
    Panel.bMainSection = true;
    Panel.DefaultDock = EUIDock::Right;
    Panel.DefaultSize = FVector2(340.0f, 420.0f);
    Panel.Draw = [this]()
    {
        Draw();
    };
    RegisterPanel(MoveTemp(Panel));
    RegisterCommands();
}

bool STerrainPanel::HandleViewInput(const FToolViewInput& Input)
{
    return FTerrainStrokes::HandleInput(Data, Editor, Input);
}

void STerrainPanel::AddViewShapes(TArray<FDebugShape>& Out) const
{
    FTerrainStrokes::AddShapes(Data, SUI::GetStyle().Colors.Accent, Out);
}

void STerrainPanel::Draw()
{
    int32 Terrains = 0;
    Editor.GetShownWorld().Each<FTerrainComponent>([&Terrains](MEntity, const FTerrainComponent&)
    {
        ++Terrains;
    });
    if (Terrains == 0)
    {
        SUI::TextWrapped("No terrain in this scene. Add a Terrain component to an entity: it starts as flat ground.",
            EUITone::Muted);
        return;
    }
    (void)SUI::Switch("Sculpt in the viewport", Data.bSculpting);
    SUI::Tooltip("The left button works the brush instead of selecting. Shift turns Raise and Lower around");
    SUI::Space();
    DrawBrush();
    SUI::Space();
    const MEntity Selected = FTerrainStrokes::FindTerrain(Editor.GetSelection());
    SUI::TextWrapped(Selected.IsValid()
            ? FString::Format("Only '{}' is sculpted, because it is selected.", Selected.GetName())
            : FString("The terrain under the mouse is sculpted. Select one to keep to it."),
        EUITone::Faint);
}

void STerrainPanel::DrawBrush()
{
    // The kinds in two rows, so each keeps its name
    static constexpr int32 RowLength = 3;
    for (int32 First = 0; First < FTerrainBrushes::Kinds.Num(); First += RowLength)
    {
        TArray<FStringView> Names;
        int32 InRow = IndexNone;
        for (int32 Index = First; Index < FMath::Min(First + RowLength, FTerrainBrushes::Kinds.Num()); ++Index)
        {
            InRow = FTerrainBrushes::Kinds[Index] == Data.Brush.Kind ? Names.Num() : InRow;
            Names.Add(FTerrainBrushes::GetName(FTerrainBrushes::Kinds[Index]));
        }
        if (SUI::Segmented(FString::Format("Terrain.Kinds{}", First), Names, InRow, {}, SUI::GetAvailableSize().X))
        {
            Data.Brush.Kind = FTerrainBrushes::Kinds[First + InRow];
            Data.bSculpting = true;
        }
    }
    SUI::Space();
    if (!SUI::BeginProperties("Terrain.Brush"))
    {
        return;
    }
    SUI::Property("Radius");
    float Meters = Data.Brush.Radius * 0.01f;
    if (SUI::SliderFloat("Terrain.Radius", Meters, SmallestBrush * 0.01f, LargestBrush * 0.01f, 1))
    {
        Data.Brush.Radius = Meters * 100.0f;
    }
    SUI::Tooltip("How far the brush reaches, in meters");
    SUI::Property("Strength");
    (void)SUI::SliderFloat("Terrain.Strength", Data.Brush.Strength, 0.0f, 1.0f);
    SUI::Tooltip("How fast it works. At 1, Raise moves the ground by the radius each second");
    SUI::Property("Falloff");
    (void)SUI::SliderFloat("Terrain.Falloff", Data.Brush.Falloff, 0.0f, 1.0f);
    SUI::Tooltip("The share of the radius over which it fades out. The inner ring shows where that starts");
    if (Data.Brush.Kind == ETerrainBrush::Noise)
    {
        SUI::Property("Bump Size");
        float Bumps = Data.Brush.NoiseScale * 0.01f;
        if (SUI::SliderFloat("Terrain.Bumps", Bumps, 0.5f, 50.0f, 1))
        {
            Data.Brush.NoiseScale = Bumps * 100.0f;
        }
        SUI::Tooltip("How large the bumps are, in meters");
    }
    SUI::Property("Along the Ground");
    bool bNormal = Data.Brush.Push == ETerrainPush::Normal;
    if (SUI::Switch("##Terrain.Push", bNormal))
    {
        Data.Brush.Push = bNormal ? ETerrainPush::Normal : ETerrainPush::Up;
    }
    SUI::Tooltip("On: pushes the way the ground faces, so cliffs can lean and overhang. Off: only up and down");
    SUI::EndProperties();
}

void STerrainPanel::RegisterCommands()
{
    FCommandDesc Sculpt("terrain.sculpt", "Sculpt Terrain");
    Sculpt.Category = "Terrain";
    Sculpt.Description = "Turns sculpting in the viewport on or off: while it is on, the left button works the brush.";
    Sculpt.Inputs.Add(FCommandInput::MakeOptional("on", "bool", "True or false; left out, it switches"));
    Sculpt.Run = [this](const MCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        Data.bSculpting = Arguments.FindArgument("on") != nullptr ? Arguments.IsOn("on") : !Data.bSculpting;
        return FCommandResult(Data.bSculpting ? "The left button sculpts the terrain." : "The left button selects.");
    };
    RegisterCommand(MoveTemp(Sculpt));

    FCommandDesc Brush("terrain.brush", "Set the Terrain Brush");
    Brush.Category = "Terrain";
    Brush.Description = "Sets the brush that sculpts terrain; what is left out stays as it is.";
    Brush.Inputs.Add(
        FCommandInput::MakeOptional("kind", "text", "Raise, Lower, Smooth, Flatten, Noise or Erase"));
    Brush.Inputs.Add(FCommandInput::MakeOptional("radius", "number", "How far it reaches, in centimeters"));
    Brush.Inputs.Add(FCommandInput::MakeOptional("strength", "number", "How hard it works, from 0 to 1"));
    Brush.Inputs.Add(FCommandInput::MakeOptional("falloff", "number", "The share of the radius that fades, from 0 to 1"));
    Brush.Inputs.Add(FCommandInput::MakeOptional("bumps", "number", "How large the bumps of Noise are, in centimeters"));
    Brush.Inputs.Add(
        FCommandInput::MakeOptional("along-ground", "bool", "True pushes the way the ground faces, false up and down"));
    Brush.Run = [this](const MCommandArguments& Arguments)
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
    Stroke.CanRun = [this]()
    {
        return !Editor.IsPlaying();
    };
    Stroke.Run = [this](const MCommandArguments& Arguments)
    {
        return MakeStroke(Arguments);
    };
    RegisterCommand(MoveTemp(Stroke));
}

/** Reads the number Name of Arguments into Value, when it was given, kept from Min to Max */
static TResult<void> ReadNumber(
    const MCommandArguments& Arguments, FStringView Name, float Min, float Max, float& Value)
{
    if (const FString* const Text = Arguments.FindArgument(Name))
    {
        const TOptional<float> Number = Text->ToFloat();
        if (!Number.IsSet())
        {
            return MakeError("--{} takes a number, not '{}'.", Name, *Text);
        }
        Value = FMath::Clamp(*Number, Min, Max);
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

TResult<FCommandResult> STerrainPanel::SetBrush(const MCommandArguments& Arguments)
{
    FTerrainBrush Brush = Data.Brush;
    if (const FString* const Kind = Arguments.FindArgument("kind"))
    {
        const TOptional<ETerrainBrush> Found = FTerrainBrushes::FindKind(*Kind);
        if (!Found.IsSet())
        {
            return MakeError("There is no brush '{}'. There are Raise, Lower, Smooth, Flatten, Noise and Erase.", *Kind);
        }
        Brush.Kind = *Found;
    }
    ENGINE_RETURN_IF_ERROR(ReadNumber(Arguments, "radius", 1.0f, 1.0e6f, Brush.Radius));
    ENGINE_RETURN_IF_ERROR(ReadNumber(Arguments, "strength", 0.0f, 1.0f, Brush.Strength));
    ENGINE_RETURN_IF_ERROR(ReadNumber(Arguments, "falloff", 0.0f, 1.0f, Brush.Falloff));
    ENGINE_RETURN_IF_ERROR(ReadNumber(Arguments, "bumps", 1.0f, 1.0e6f, Brush.NoiseScale));
    if (Arguments.FindArgument("along-ground") != nullptr)
    {
        Brush.Push = Arguments.IsOn("along-ground") ? ETerrainPush::Normal : ETerrainPush::Up;
    }
    Data.Brush = Brush;
    return FCommandResult(FString::Format("The brush is {}, {} cm wide on each side.",
        FTerrainBrushes::GetName(Brush.Kind), Brush.Radius));
}

TResult<FCommandResult> STerrainPanel::MakeStroke(const MCommandArguments& Arguments)
{
    const TResult<MEntity> Entity = FWorldCommands::FindEntity(Editor.GetShownWorld(), Arguments.GetArgument("entity"));
    ENGINE_RETURN_IF_ERROR(Entity);
    if (!Entity->HasComponent<FTerrainComponent>())
    {
        return MakeError("'{}' has no Terrain component.", Entity->GetName());
    }
    const TResult<FVector2> From = ReadPlace(Arguments.GetArgument("from"));
    ENGINE_RETURN_IF_ERROR(From);
    const TResult<FVector2> To = ReadPlace(Arguments.GetArgumentOr("to", Arguments.GetArgument("from")));
    ENGINE_RETURN_IF_ERROR(To);
    float Time = 1.0f;
    ENGINE_RETURN_IF_ERROR(ReadNumber(Arguments, "time", 0.0f, 600.0f, Time));
    FTerrainStrokes::End(Data, Editor);
    const TResult<FTerrainGround> Ground = FTerrainStrokes::GetSculpts(Editor).GetGround(Entity->GetComponent<FTerrainComponent>());
    ENGINE_RETURN_IF_ERROR(Ground);
    FTerrainSpot Spot;
    Spot.Terrain = *Entity;
    Spot.Point = FVector(From->X, From->Y, FTerrainSurface::SampleHeight(*Ground, *From));
    ENGINE_RETURN_IF_ERROR(FTerrainStrokes::Begin(Data, Editor, Spot));

    // The brush follows the ground, as the mouse does
    const int32 Steps = FMath::Max(static_cast<int32>(FMath::Round(Time / StrokeStep)), 1);
    for (int32 Step = 1; Step <= Steps; ++Step)
    {
        const FVector2 Place = *From + (*To - *From) * (static_cast<float>(Step) / static_cast<float>(Steps));
        const FVector Point = FVector(Place.X, Place.Y, FTerrainSurface::SampleHeight(Data.Stroke.Ground, Place));
        FTerrainStrokes::Continue(Data, Editor, Data.Brush, Point, Time / static_cast<float>(Steps));
    }
    FTerrainStrokes::End(Data, Editor);
    return FCommandResult(FString::Format("{} '{}'.", FTerrainBrushes::GetName(Data.Brush.Kind), Entity->GetName()));
}
