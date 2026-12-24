#include "TerrainPanel/UI/STerrainPanel.h"

#include "Application/MApplication.h"
#include "Commands/Library/FWorldCommands.h"
#include "Commands/MCommandArguments.h"
#include "Debug/DebugTypes.h"
#include "EditorContext/MEditorContext.h"
#include "Modules/MRegistries.h"
#include "Terrain/Components/TerrainComponents.h"
#include "Terrain/Library/FTerrainBrushes.h"
#include "Terrain/Library/FTerrainSurface.h"
#include "Terrain/MTerrain.h"
#include "Terrain/MTerrainSculpts.h"
#include "TerrainPanel/Library/FTerrainStrokes.h"
#include "TerrainPieces/Library/FTerrainPieces.h"
#include "TerrainPieces/MTerrainPieces.h"
#include "Transactions/MTransactions.h"
#include "UI/Data/FUIPanelDesc.h"
#include "UI/Widgets/SUI.h"
#include "World/MWorld.h"

/** The smallest and the largest brush of the slider, in centimeters */
static constexpr float SmallestBrush = 50.0f;
static constexpr float LargestBrush = 10000.0f;

/** How long terrain.stroke works for each step along its way, in seconds */
static constexpr float StrokeStep = 1.0f / 30.0f;

/** The sides of a new terrain that the slider offers, in meters */
static constexpr float SmallestTerrain = 50.0f;
static constexpr float LargestTerrain = 4000.0f;

/** The points along a side that a new terrain can have */
static constexpr int32 Resolutions[] = {257, 513, 1025, 2049};

/** The first brush that paints among FTerrainBrushes::Kinds */
static constexpr int32 FirstPaint = 6;

STerrainPanel::STerrainPanel(MEditorContext& InEditor)
    : MEditorTool(InEditor), Editor(InEditor)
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
        Draw();
    };
    RegisterPanel(MoveTemp(Panel));
    RegisterCommands();
}

void STerrainPanel::Update()
{
    // In the mode, the left button works the brush unless another tool has it
    if (Editor.GetMode() == ModeId && Data.Section != ETerrainSection::Pieces && Editor.GetViewTool().IsEmpty())
    {
        FTerrainStrokes::SetOn(Data, Editor, true);
    }
    if (!Data.New.IsValid())
    {
        return;
    }
    const MTerrain* const Terrains = Data.New.GetWorld()->FindSubsystem<MTerrain>();
    if (Editor.GetSelection() != Data.New)
    {
        Data.New = MEntity();
    }
    else if (Terrains != nullptr && Terrains->FindGround(Data.New).IsValid() && !Terrains->IsLoading())
    {
        (void)Editor.RunCommand("view.focus");
        Data.New = MEntity();
    }
}

bool STerrainPanel::HandleViewInput(const FToolViewInput& Input)
{
    return FTerrainStrokes::HandleInput(Data, Editor, Input);
}

void STerrainPanel::AddViewShapes(TArray<FDebugShape>& Out) const
{
    FTerrainStrokes::AddShapes(Data, SUI::GetStyle().Colors.Accent, Out);
    if (Editor.GetMode() == ModeId && Data.Section == ETerrainSection::Pieces)
    {
        FTerrainPieces::AddOutlines(Editor.GetSelection(), SUI::GetStyle().Colors.Accent, Out);
    }
}

bool STerrainPanel::FindBounds(MEntity Entity, FVector& OutMin, FVector& OutMax) const
{
    // Around the lines that show it, as far as they go
    TArray<FDebugShape> Lines;
    FTerrainPieces::AddOutlines(Entity, FColor::White(), Lines);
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

void STerrainPanel::Draw()
{
    int32 Terrains = 0;
    Editor.GetShownWorld().Each<FTerrainComponent>([&Terrains](MEntity, const FTerrainComponent&)
    {
        ++Terrains;
    });
    if (Terrains == 0)
    {
        DrawNew();
        return;
    }
    const auto IsShown = [this](ETerrainSection Section)
    {
        return Data.Section == Section;
    };
    const FUITool Sections[] = {
        FUITool("Sculpt", "Brushes that shape the ground", EUIIcon::Hammer, IsShown(ETerrainSection::Sculpt)),
        FUITool("Paint", "Brushes that paint surfaces on the ground", EUIIcon::Palette, IsShown(ETerrainSection::Paint)),
        FUITool("Pieces", "Hills, roads, caves and water that stay movable", EUIIcon::Layers, IsShown(ETerrainSection::Pieces))};
    if (const int32 Section = SUI::Tools("Terrain.Sections", Sections); Section != IndexNone)
    {
        Data.Section = static_cast<ETerrainSection>(Section);
        FTerrainStrokes::SetOn(Data, Editor, false);
    }
    SUI::Separator();
    SUI::Space();
    if (Data.Section == ETerrainSection::Pieces)
    {
        DrawPieces();
        return;
    }
    const bool bPaint = Data.Section == ETerrainSection::Paint;
    const TArrayView<const ETerrainBrush> Kinds = FTerrainBrushes::Kinds;
    DrawBrush(bPaint ? Kinds.Slice(FirstPaint, Kinds.Num() - FirstPaint) : Kinds.Slice(0, FirstPaint));
    SUI::Space();
    SUI::TextWrapped(bPaint ? "Hold the left button over the ground to paint. Shift unpaints."
                            : "Hold the left button over the ground to sculpt. Shift turns Raise and Lower around.",
        EUITone::Muted);
    SUI::Space();
    const MEntity Selected = FTerrainPieces::FindTerrain(Editor.GetSelection());
    SUI::TextWrapped(Selected.IsValid()
            ? FString::Format("The brush keeps to '{}', because it is selected.", Selected.GetName())
            : FString("The brush works on the terrain under the mouse. Select one to keep to it."),
        EUITone::Faint);
}

void STerrainPanel::DrawNew()
{
    SUI::TextWrapped("This scene has no terrain yet. A new one is flat, with a few plain surfaces to paint.", EUITone::Muted);
    SUI::Space();
    if (SUI::BeginProperties("Terrain.New"))
    {
        SUI::Property("Size");
        (void)SUI::SliderFloat("Terrain.NewSize", Data.NewSize, SmallestTerrain, LargestTerrain, 0);
        SUI::Tooltip("How long each side is, in meters");
        SUI::Property("Points");
        int32 Choice = 0;
        while (Choice + 1 < TArrayView<const int32>(Resolutions).Num() && Resolutions[Choice] < Data.NewResolution)
        {
            ++Choice;
        }
        static constexpr FStringView Names[] = {"257", "513", "1025", "2049"};
        if (SUI::Segmented("Terrain.NewPoints", Names, Choice))
        {
            Data.NewResolution = Resolutions[Choice];
        }
        SUI::Tooltip("How many points the ground has along each side. More show finer shapes and need more memory");
        SUI::EndProperties();
    }
    SUI::TextWrapped(
        FString::Format("A point every {:.2f} m.", Data.NewSize / static_cast<float>(Data.NewResolution - 1)), EUITone::Faint);
    SUI::Space();
    if (SUI::Button("Make a Terrain", EUIButton::Primary, EUIIcon::Plus))
    {
        MCommandArguments Arguments;
        Arguments.SetArgument("size", FString::Format("{}", Data.NewSize * 100.0f));
        Arguments.SetArgument("points", FString::Format("{}", Data.NewResolution));
        if (Editor.RunCommand("terrain.create", Arguments).IsSet())
        {
            // Ground is worked on in perspective, with all of it in view once it is made
            (void)Editor.RunCommand("view.perspective");
            Data.New = Editor.GetSelection();
        }
    }
}

void STerrainPanel::DrawBrush(TArrayView<const ETerrainBrush> Kinds)
{
    if (!Kinds.Contains(Data.Brush.Kind))
    {
        Data.Brush.Kind = Kinds[0];
    }

    TArray<FUITool> Tools;
    for (const ETerrainBrush Kind : Kinds)
    {
        Tools.Add(FUITool(FTerrainBrushes::GetName(Kind), GetDescription(Kind), GetDrawing(Kind), Kind == Data.Brush.Kind));
    }
    if (const int32 Pressed = SUI::Tools("Terrain.Kinds", Tools); Pressed != IndexNone)
    {
        Data.Brush.Kind = Kinds[Pressed];
        FTerrainStrokes::SetOn(Data, Editor, true);
    }
    DrawChosen(FTerrainBrushes::GetName(Data.Brush.Kind), GetDescription(Data.Brush.Kind));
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
    if (Data.Brush.Kind == ETerrainBrush::Paint || Data.Brush.Kind == ETerrainBrush::Unpaint)
    {
        SUI::Property("Steepest");
        (void)SUI::SliderFloat("Terrain.Steepest", Data.Brush.Slope.Y, 0.0f, 90.0f, 0);
        SUI::Tooltip("Paints only ground less steep than this, in degrees. At 90, all of it");
        SUI::Property("Flattest");
        (void)SUI::SliderFloat("Terrain.Flattest", Data.Brush.Slope.X, 0.0f, 90.0f, 0);
        SUI::Tooltip("Paints only ground steeper than this, in degrees, such as cliffs. At 0, all of it");
        SUI::EndProperties();
        DrawSurfaces();
        return;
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

void STerrainPanel::DrawChosen(FStringView Name, FStringView Description)
{
    SUI::Space();
    SUI::TextInFont(Name, EUIFont::Strong);
    SUI::TextWrapped(Description, EUITone::Muted);
}

FStringView STerrainPanel::GetDrawing(ETerrainBrush Kind)
{
    switch (Kind)
    {
    case ETerrainBrush::Raise: return "M 2 20 C 7 20 8 14 12 14 C 16 14 17 20 22 20 M 12 10 L 12 3 M 9 6 L 12 3 L 15 6";
    case ETerrainBrush::Lower: return "M 2 14 C 7 14 8 20 12 20 C 16 20 17 14 22 14 M 12 3 L 12 11 M 9 8 L 12 11 L 15 8";
    case ETerrainBrush::Smooth: return "M 2 9 L 5 4 L 8 9 L 11 4 M 2 18 C 5 11 9 11 12 16 C 15 21 19 21 22 14";
    case ETerrainBrush::Flatten: return "M 2 18 L 22 18 M 7 3 L 7 12 M 4 9 L 7 12 L 10 9 M 17 3 L 17 12 M 14 9 L 17 12 L 20 9";
    case ETerrainBrush::Noise: return "M 2 18 L 5 11 L 8 16 L 11 6 L 14 15 L 17 9 L 19 14 L 22 11";
    case ETerrainBrush::Erase: return "M 8 20 L 3 15 L 14 4 L 20 10 L 10 20 Z M 8.5 9.5 L 14.5 15.5 M 10 20 L 21 20";
    case ETerrainBrush::Paint: return "M 20 3 L 10 13 M 10 13 C 6.5 12.5 5 15 5 17 C 5 19.5 3.5 20.5 2.5 20.5 C 7 22.5 12.5 21 13 16.5 L 21 4";
    case ETerrainBrush::Unpaint:
        return "M 20 3 L 10 13 M 10 13 C 6.5 12.5 5 15 5 17 C 5 19.5 3.5 20.5 2.5 20.5 C 7 22.5 12.5 21 13 16.5 L 21 4 M 16 19 L 22 19";
    }
    return {};
}

FStringView STerrainPanel::GetDescription(ETerrainBrush Kind)
{
    switch (Kind)
    {
    case ETerrainBrush::Raise: return "Pushes the ground out";
    case ETerrainBrush::Lower: return "Pushes the ground in";
    case ETerrainBrush::Smooth: return "Evens out bumps";
    case ETerrainBrush::Flatten: return "Makes the ground as even as the slope where the stroke begins";
    case ETerrainBrush::Noise: return "Makes the ground rough";
    case ETerrainBrush::Erase: return "Takes back what brushes sculpted";
    case ETerrainBrush::Paint: return "Paints the surface that is chosen below";
    case ETerrainBrush::Unpaint: return "Takes back what brushes painted";
    }
    return {};
}

void STerrainPanel::DrawSurfaces()
{
    if (Data.Brush.Kind != ETerrainBrush::Paint)
    {
        return;
    }
    const MEntity Terrain = FindPainted();
    if (!Terrain.IsValid())
    {
        SUI::TextWrapped("Select a terrain to see its surfaces.", EUITone::Muted);
        return;
    }
    SUI::Space();
    const TArray<FMaterialLayer>& Layers = Terrain.GetComponent<FTerrainComponent>().Layers;
    static constexpr FUIColumn Columns[] = {FUIColumn::Stretched("Surface")};
    if (!Layers.IsEmpty() && SUI::BeginTable("Terrain.Surfaces", Columns))
    {
        for (int32 Index = 0; Index < FMath::Min(Layers.Num(), FMeshMaterial::MaxLayers); ++Index)
        {
            SUI::TableRow();
            SUI::TableColumn();
            if (SUI::SelectableRow(FString::Format("Terrain.Surface{}", Index), Data.Brush.Surface == Index))
            {
                Data.Brush.Surface = Index;
                FTerrainStrokes::SetOn(Data, Editor, true);
            }
            SUI::Swatch(Layers[Index].Color);
            SUI::SameLine();
            SUI::Text(GetSurfaceName(Layers, Index));
        }
        SUI::EndTable();
    }
    if (Layers.Num() < FMeshMaterial::MaxLayers && SUI::Button("Add Surface", EUIButton::Secondary, EUIIcon::Plus))
    {
        AddSurface(Terrain);
    }
    SUI::Tooltip("The images, color and name of each surface are under Layers in the terrain's details");
}

void STerrainPanel::AddSurface(MEntity Terrain)
{
    MTransactions& Transactions = Editor.GetTransactions();
    Transactions.Begin("Add Surface", EChangeSource::Editor);
    Transactions.Modify(Terrain);
    FTerrainComponent& Component = Terrain.EditComponent<FTerrainComponent>();
    FMaterialLayer Layer;
    Layer.Name = FString::Format("Surface {}", Component.Layers.Num() + 1);
    Component.Layers.Add(Layer);
    Data.Brush.Surface = Component.Layers.Num() - 1;
    Transactions.End();
    Editor.Select(Terrain);
}

void STerrainPanel::DrawPieces()
{
    const TArray<FTerrainPieceDesc>& Pieces = Editor.GetApplication().GetRegistries().GetRegistry<MTerrainPieces>().GetAll();
    TArray<FString> Groups;
    for (const FTerrainPieceDesc& Piece : Pieces)
    {
        if (!Groups.Contains(Piece.Group))
        {
            Groups.Add(Piece.Group);
        }
    }
    for (const FString& Group : Groups)
    {
        SUI::SectionLabel(Group);
        TArray<FUITool> Tools;
        TArray<FName> Ids;
        for (const FTerrainPieceDesc& Piece : Pieces)
        {
            if (Piece.Group == Group)
            {
                const bool bPlacing = FTerrainStrokes::IsOn(Editor) && Data.Piece == Piece.Id;
                Tools.Add(FUITool(Piece.Name, Piece.Description, Piece.Drawing, bPlacing));
                Ids.Add(Piece.Id);
            }
        }
        if (const int32 Pressed = SUI::Tools(FString::Format("Terrain.{}", Group), Tools); Pressed != IndexNone)
        {
            const bool bPlacing = Tools[Pressed].bOn;
            FTerrainStrokes::SetOn(Data, Editor, !bPlacing);
            Data.Piece = bPlacing ? FName() : Ids[Pressed];
        }
        SUI::Space();
    }
    if (const FTerrainPieceDesc* const Placed = Editor.GetApplication().GetRegistries().GetRegistry<MTerrainPieces>().FindDesc(Data.Piece))
    {
        DrawChosen(Placed->Name, Placed->Description);
        SUI::TextWrapped("Click the ground in the viewport to place it. Esc stops.", EUITone::Accent);
        SUI::Space();
    }
    const MEntity Terrain = FindPainted();
    if (!Terrain.IsValid())
    {
        SUI::TextWrapped("Select a terrain to see what changes its ground.", EUITone::Muted);
        return;
    }
    TArray<MEntity> Modifiers;
    FTerrainPieces::GatherModifiers(Terrain, Modifiers);
    SUI::SectionLabel("Modifiers");
    SUI::Tooltip("What changes the ground without touching what brushes made. Each works on top of those above it");
    DrawOrder("Terrain.Modifiers", Modifiers);
    TArray<MEntity> Volumes;
    FTerrainPieces::GatherVolumes(Terrain, Volumes);
    if (!Volumes.IsEmpty())
    {
        SUI::Space();
        SUI::SectionLabel("Caves and Arches");
        SUI::Tooltip("What digs into the ground that the modifiers made, or adds to it. A pillar after a cave stands in it");
        DrawOrder("Terrain.Volumes", Volumes);
    }
}

void STerrainPanel::DrawOrder(FStringView Id, const TArray<MEntity>& Entities)
{
    if (Entities.IsEmpty())
    {
        SUI::TextWrapped("None yet.", EUITone::Muted);
        return;
    }
    static constexpr FUIColumn Columns[] = {
        FUIColumn::Fixed("", 44.0f), FUIColumn::Stretched("Name"), FUIColumn::Fixed("", 28.0f), FUIColumn::Fixed("", 28.0f)};
    if (!SUI::BeginTable(Id, Columns, SUI::GetTableHeight(Entities.Num(), false), false))
    {
        return;
    }
    for (int32 Index = 0; Index < Entities.Num(); ++Index)
    {
        const MEntity Entity = Entities[Index];
        const SUIIdScope RowScope(FString::Format("{}", Entity.GetNumber()));
        SUI::TableRow();
        SUI::TableColumn();
        bool bActive = Entity.IsActiveSelf();
        if (SUI::Switch(FString::Format("##Terrain.Active{}", Entity.GetNumber()), bActive))
        {
            MCommandArguments Arguments;
            Arguments.SetArgument("entity", FWorldCommands::GetReference(Entity));
            Arguments.SetArgument("active", bActive ? "true" : "false");
            (void)Editor.RunCommand("entity.setActive", Arguments);
        }
        SUI::TableColumn();
        if (SUI::SelectableRow(FString::Format("Terrain.Modifier{}", Entity.GetNumber()), Editor.IsSelected(Entity)))
        {
            Editor.Select(Entity);
        }
        SUI::Text(Entity.GetName(), bActive ? EUITone::Normal : EUITone::Faint);
        SUI::TableColumn();
        if (Index > 0)
        {
            if (SUI::IconButton(EUIIcon::ChevronUp, "Works before the one above, which then lies on top of it"))
            {
                MoveInOrder(Entities, Index, -1);
            }
        }
        SUI::TableColumn();
        if (Index + 1 < Entities.Num())
        {
            if (SUI::IconButton(EUIIcon::ChevronDown, "Works after the one below, on top of it"))
            {
                MoveInOrder(Entities, Index, 1);
            }
        }
    }
    SUI::EndTable();
}

void STerrainPanel::MoveInOrder(const TArray<MEntity>& Entities, int32 Index, int32 Step)
{
    if (!Entities.IsValidIndex(Index + Step))
    {
        return;
    }
    TArray<MEntity> Order = Entities;
    Swap(Order[Index], Order[Index + Step]);
    MTransactions& Transactions = Editor.GetTransactions();
    Transactions.Begin(FString::Format("Reorder {}", Entities[Index].GetName()), EChangeSource::Editor);
    for (int32 Place = 0; Place < Order.Num(); ++Place)
    {
        // Numbered anew, as those with the same number follow the Outliner
        if (*FTerrainPieces::FindOrder(Order[Place]) != Place)
        {
            Transactions.Modify(Order[Place]);
            *FTerrainPieces::FindOrderToEdit(Order[Place]) = Place;
        }
    }
    Transactions.End();
}

MEntity STerrainPanel::FindPainted() const
{
    MEntity Terrain = FTerrainPieces::FindTerrain(Editor.GetSelection());
    int32 Count = 0;
    MEntity Only;
    Editor.GetShownWorld().Each<FTerrainComponent>([&Count, &Only](MEntity Entity, const FTerrainComponent&)
    {
        ++Count;
        Only = Entity;
    });
    return !Terrain.IsValid() && Count == 1 ? Only : Terrain;
}

FString STerrainPanel::GetSurfaceName(const TArray<FMaterialLayer>& Layers, int32 Index)
{
    return Layers[Index].Name.IsEmpty() ? FString::Format("Surface {}", Index + 1) : Layers[Index].Name;
}

void STerrainPanel::RegisterCommands()
{
    RegisterPieceCommands();
    FCommandDesc Sculpt("terrain.sculpt", "Sculpt Terrain");
    Sculpt.Category = "Terrain";
    Sculpt.Description = "Turns the brushes of Terrain mode on, or ends the mode: while they are on, the left button sculpts.";
    Sculpt.Inputs.Add(FCommandInput::MakeOptional("on", "bool", "True or false; left out, it switches"));
    Sculpt.Run = [this](const MCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        const bool bOn = Arguments.FindArgument("on") != nullptr ? Arguments.IsOn("on") : !FTerrainStrokes::IsOn(Editor);
        if (bOn)
        {
            Data.Section = Data.Section == ETerrainSection::Pieces ? ETerrainSection::Sculpt : Data.Section;
            FTerrainStrokes::SetOn(Data, Editor, true);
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
    Stroke.RunsWhen = "while the game is stopped";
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

void STerrainPanel::RegisterPieceCommands()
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
    Create.Run = [this](const MCommandArguments& Arguments)
    {
        return CreateTerrain(Arguments);
    };
    RegisterCommand(MoveTemp(Create));

    FString Kinds;
    for (const FTerrainPieceDesc& Piece : Editor.GetApplication().GetRegistries().GetRegistry<MTerrainPieces>().GetAll())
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
    Add.Run = [this](const MCommandArguments& Arguments)
    {
        return AddPiece(Arguments);
    };
    RegisterCommand(MoveTemp(Add));
}

TResult<FCommandResult> STerrainPanel::SetBrush(const MCommandArguments& Arguments)
{
    FTerrainBrush Brush = Data.Brush;
    if (const FString* const Kind = Arguments.FindArgument("kind"))
    {
        const TOptional<ETerrainBrush> Found = FTerrainBrushes::FindKind(*Kind);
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
    Brush.Surface = FMath::RoundToInt(Surface) - 1;
    if (Arguments.FindArgument("along-ground") != nullptr)
    {
        Brush.Push = Arguments.IsOn("along-ground") ? ETerrainPush::Normal : ETerrainPush::Up;
    }
    Data.Brush = Brush;
    const bool bPaint = Brush.Kind == ETerrainBrush::Paint || Brush.Kind == ETerrainBrush::Unpaint;
    Data.Section = bPaint ? ETerrainSection::Paint : ETerrainSection::Sculpt;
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

TResult<FCommandResult> STerrainPanel::CreateTerrain(const MCommandArguments& Arguments)
{
    FTerrainComponent Terrain;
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
    MCommandArguments Creation;
    Creation.SetArgument("name", Arguments.GetArgumentOr("name", "Terrain"));
    Creation.SetArgument("location", "[0, 0, 0]");
    const TOptional<FCommandResult> Made = Editor.RunCommand("entity.create", Creation);
    const MEntity Entity = Made.IsSet() ? FWorldCommands::GetResultEntity(Editor.GetShownWorld(), *Made) : MEntity();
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

TResult<FCommandResult> STerrainPanel::AddPiece(const MCommandArguments& Arguments)
{
    const FString Name = Arguments.GetArgument("piece");
    const FTerrainPieceDesc* Desc = nullptr;
    for (const FTerrainPieceDesc& Piece : Editor.GetApplication().GetRegistries().GetRegistry<MTerrainPieces>().GetAll())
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
    MEntity Terrain = FindPainted();
    if (const FString* const Reference = Arguments.FindArgument("terrain"))
    {
        const TResult<MEntity> Named = FWorldCommands::FindEntity(Editor.GetShownWorld(), *Reference);
        ENGINE_RETURN_IF_ERROR(Named);
        Terrain = FTerrainPieces::FindTerrain(*Named);
    }
    if (!Terrain.IsValid())
    {
        return MakeError("Name the terrain, or make one with terrain.create.");
    }
    if (Arguments.FindArgument("at") == nullptr)
    {
        FTerrainStrokes::SetOn(Data, Editor, true);
        Data.Section = ETerrainSection::Pieces;
        Data.Piece = Desc->Id;
        return FCommandResult(FString::Format("The next click on the ground places the {}.", Desc->Name));
    }
    const TResult<FVector2> Place = ReadPlace(Arguments.GetArgument("at"));
    ENGINE_RETURN_IF_ERROR(Place);
    const TOptional<FTerrainSpot> Spot = FTerrainPieces::FindSpot(Terrain, *Place);
    if (!Spot.IsSet())
    {
        return MakeError("The ground of '{}' is not made yet.", Terrain.GetName());
    }
    const TResult<MEntity> Placed = FTerrainPieces::Place(Editor, *Desc, *Spot);
    ENGINE_RETURN_IF_ERROR(Placed);
    return FCommandResult(FString::Format("Added '{}'.", Placed->GetName()), Placed->GetNumber());
}
