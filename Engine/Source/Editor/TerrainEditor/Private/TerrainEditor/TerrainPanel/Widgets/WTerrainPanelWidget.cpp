#include "TerrainEditor/TerrainPanel/Widgets/WTerrainPanelWidget.h"

#include "Application/Objects/MApplication.h"
#include "Authoring/Commands/Libraries/LWorldCommandsLibrary.h"
#include "Authoring/Transactions/Objects/MTransactions.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "Terrain/Components/CTerrainComponent.h"
#include "Terrain/Libraries/LTerrainBrushesLibrary.h"
#include "Terrain/Libraries/LTerrainOutlinesLibrary.h"
#include "TerrainEditor/TerrainPanel/Libraries/LTerrainStrokesLibrary.h"
#include "TerrainEditor/TerrainPanel/Tools/MTerrainTool.h"
#include "TerrainEditor/TerrainPieces/Libraries/LTerrainPiecesLibrary.h"
#include "TerrainEditor/TerrainPieces/Registries/MTerrainPieceRegistry.h"
#include "UI/Libraries/LUILibrary.h"
#include "World/Objects/MWorld.h"

/** The smallest and the largest brush of the slider, in centimeters */
static constexpr float SmallestBrush = 50.0f;
static constexpr float LargestBrush = 10000.0f;

/** The sides of a new terrain that the slider offers, in meters */
static constexpr float SmallestTerrain = 50.0f;
static constexpr float LargestTerrain = 4000.0f;

/** The points along a side that a new terrain can have */
static constexpr int32 Resolutions[] = {257, 513, 1025, 2049};

/** The first brush that paints among LTerrainBrushesLibrary::Kinds */
static constexpr int32 FirstPaint = 6;

WTerrainPanelWidget::WTerrainPanelWidget(IEditorContext& InEditor, FTerrainPanelData& InData, MTerrainTool& InTool)
    : Editor(InEditor), Data(InData), Tool(InTool)
{
}

void WTerrainPanelWidget::Draw()
{
    int32 Terrains = 0;
    Editor.GetShownWorld().Each<CTerrainComponent>([&Terrains](FEntity, const CTerrainComponent&)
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
    if (const int32 Section = LUILibrary::Tools("Terrain.Sections", Sections); Section != IndexNone)
    {
        Data.Section = static_cast<ETerrainSection>(Section);
        LTerrainStrokesLibrary::SetOn(Data, Editor, false);
    }
    LUILibrary::Separator();
    LUILibrary::Space();
    if (Data.Section == ETerrainSection::Pieces)
    {
        DrawPieces();
        return;
    }
    const bool bPaint = Data.Section == ETerrainSection::Paint;
    const TArrayView<const ETerrainBrush> Kinds = LTerrainBrushesLibrary::Kinds;
    DrawBrush(bPaint ? Kinds.Slice(FirstPaint, Kinds.Num() - FirstPaint) : Kinds.Slice(0, FirstPaint));
    LUILibrary::Space();
    LUILibrary::TextWrapped(bPaint ? "Hold the left button over the ground to paint. Shift unpaints."
                            : "Hold the left button over the ground to sculpt. Shift turns Raise and Lower around.",
        EUITone::Muted);
    LUILibrary::Space();
    const FEntity Selected = LTerrainOutlinesLibrary::FindTerrain(Editor.GetSelection());
    LUILibrary::TextWrapped(Selected.IsValid()
            ? FString::Format("The brush keeps to '{}', because it is selected.", Selected.GetName())
            : FString("The brush works on the terrain under the mouse. Select one to keep to it."),
        EUITone::Faint);
}

void WTerrainPanelWidget::DrawNew()
{
    LUILibrary::TextWrapped("This scene has no terrain yet. A new one is flat, with a few plain surfaces to paint.", EUITone::Muted);
    LUILibrary::Space();
    if (LUILibrary::BeginProperties("Terrain.New"))
    {
        LUILibrary::Property("Size");
        (void)LUILibrary::SliderFloat("Terrain.NewSize", Data.NewSize, SmallestTerrain, LargestTerrain, 0);
        LUILibrary::Tooltip("How long each side is, in meters");
        LUILibrary::Property("Points");
        int32 Choice = 0;
        while (Choice + 1 < TArrayView<const int32>(Resolutions).Num() && Resolutions[Choice] < Data.NewResolution)
        {
            ++Choice;
        }
        static constexpr FStringView Names[] = {"257", "513", "1025", "2049"};
        if (LUILibrary::Segmented("Terrain.NewPoints", Names, Choice))
        {
            Data.NewResolution = Resolutions[Choice];
        }
        LUILibrary::Tooltip("How many points the ground has along each side. More show finer shapes and need more memory");
        LUILibrary::EndProperties();
    }
    LUILibrary::TextWrapped(
        FString::Format("A point every {:.2f} m.", Data.NewSize / static_cast<float>(Data.NewResolution - 1)), EUITone::Faint);
    LUILibrary::Space();
    if (LUILibrary::Button("Make a Terrain", EUIButton::Primary, EUIIcon::Plus))
    {
        FCommandArguments Arguments;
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

void WTerrainPanelWidget::DrawBrush(TArrayView<const ETerrainBrush> Kinds)
{
    if (!Kinds.Contains(Data.Brush.Kind))
    {
        Data.Brush.Kind = Kinds[0];
    }

    TArray<FUITool> Tools;
    for (const ETerrainBrush Kind : Kinds)
    {
        Tools.Add(FUITool(LTerrainBrushesLibrary::GetName(Kind), GetDescription(Kind), GetIcon(Kind), Kind == Data.Brush.Kind));
    }
    if (const int32 Pressed = LUILibrary::Tools("Terrain.Kinds", Tools); Pressed != IndexNone)
    {
        Data.Brush.Kind = Kinds[Pressed];
        LTerrainStrokesLibrary::SetOn(Data, Editor, true);
    }
    DrawChosen(LTerrainBrushesLibrary::GetName(Data.Brush.Kind), GetDescription(Data.Brush.Kind));
    LUILibrary::Space();
    if (!LUILibrary::BeginProperties("Terrain.Brush"))
    {
        return;
    }
    LUILibrary::Property("Radius");
    float Meters = Data.Brush.Radius * 0.01f;
    if (LUILibrary::SliderFloat("Terrain.Radius", Meters, SmallestBrush * 0.01f, LargestBrush * 0.01f, 1))
    {
        Data.Brush.Radius = Meters * 100.0f;
    }
    LUILibrary::Tooltip("How far the brush reaches, in meters");
    LUILibrary::Property("Strength");
    (void)LUILibrary::SliderFloat("Terrain.Strength", Data.Brush.Strength, 0.0f, 1.0f);
    LUILibrary::Tooltip("How fast it works. At 1, Raise moves the ground by the radius each second");
    LUILibrary::Property("Falloff");
    (void)LUILibrary::SliderFloat("Terrain.Falloff", Data.Brush.Falloff, 0.0f, 1.0f);
    LUILibrary::Tooltip("The share of the radius over which it fades out. The inner ring shows where that starts");
    if (Data.Brush.Kind == ETerrainBrush::Noise)
    {
        LUILibrary::Property("Bump Size");
        float Bumps = Data.Brush.NoiseScale * 0.01f;
        if (LUILibrary::SliderFloat("Terrain.Bumps", Bumps, 0.5f, 50.0f, 1))
        {
            Data.Brush.NoiseScale = Bumps * 100.0f;
        }
        LUILibrary::Tooltip("How large the bumps are, in meters");
    }
    if (Data.Brush.Kind == ETerrainBrush::Paint || Data.Brush.Kind == ETerrainBrush::Unpaint)
    {
        LUILibrary::Property("Steepest");
        (void)LUILibrary::SliderFloat("Terrain.Steepest", Data.Brush.Slope.Y, 0.0f, 90.0f, 0);
        LUILibrary::Tooltip("Paints only ground less steep than this, in degrees. At 90, all of it");
        LUILibrary::Property("Flattest");
        (void)LUILibrary::SliderFloat("Terrain.Flattest", Data.Brush.Slope.X, 0.0f, 90.0f, 0);
        LUILibrary::Tooltip("Paints only ground steeper than this, in degrees, such as cliffs. At 0, all of it");
        LUILibrary::EndProperties();
        DrawSurfaces();
        return;
    }
    LUILibrary::Property("Along the Ground");
    bool bNormal = Data.Brush.Push == ETerrainPush::Normal;
    if (LUILibrary::Switch("##Terrain.Push", bNormal))
    {
        Data.Brush.Push = bNormal ? ETerrainPush::Normal : ETerrainPush::Up;
    }
    LUILibrary::Tooltip("On: pushes the way the ground faces, so cliffs can lean and overhang. Off: only up and down");
    LUILibrary::EndProperties();
}

void WTerrainPanelWidget::DrawChosen(FStringView Name, FStringView Description)
{
    LUILibrary::Space();
    LUILibrary::TextInFont(Name, EUIFont::Strong);
    LUILibrary::TextWrapped(Description, EUITone::Muted);
}

FUIIcon WTerrainPanelWidget::GetIcon(ETerrainBrush Kind)
{
    switch (Kind)
    {
    case ETerrainBrush::Raise: return "TerrainEditor.Raise";
    case ETerrainBrush::Lower: return "TerrainEditor.Lower";
    case ETerrainBrush::Smooth: return "TerrainEditor.Smooth";
    case ETerrainBrush::Flatten: return "TerrainEditor.Flatten";
    case ETerrainBrush::Noise: return "TerrainEditor.Noise";
    case ETerrainBrush::Erase: return "TerrainEditor.Erase";
    case ETerrainBrush::Paint: return "TerrainEditor.Paint";
    case ETerrainBrush::Unpaint: return "TerrainEditor.Unpaint";
    }
    return {};
}

FStringView WTerrainPanelWidget::GetDescription(ETerrainBrush Kind)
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

void WTerrainPanelWidget::DrawSurfaces()
{
    if (Data.Brush.Kind != ETerrainBrush::Paint)
    {
        return;
    }
    const FEntity Terrain = Tool.FindPainted();
    if (!Terrain.IsValid())
    {
        LUILibrary::TextWrapped("Select a terrain to see its surfaces.", EUITone::Muted);
        return;
    }
    LUILibrary::Space();
    const TArray<FMaterialLayer>& Layers = Terrain.GetComponent<CTerrainComponent>().Layers;
    static constexpr FUIColumn Columns[] = {FUIColumn::Stretched("Surface")};
    if (!Layers.IsEmpty() && LUILibrary::BeginTable("Terrain.Surfaces", Columns))
    {
        for (int32 Index = 0; Index < LMathLibrary::Min(Layers.Num(), FMeshMaterial::MaxLayers); ++Index)
        {
            LUILibrary::TableRow();
            LUILibrary::TableColumn();
            if (LUILibrary::SelectableRow(FString::Format("Terrain.Surface{}", Index), Data.Brush.Surface == Index))
            {
                Data.Brush.Surface = Index;
                LTerrainStrokesLibrary::SetOn(Data, Editor, true);
            }
            LUILibrary::Swatch(Layers[Index].Color);
            LUILibrary::SameLine();
            LUILibrary::Text(GetSurfaceName(Layers, Index));
        }
        LUILibrary::EndTable();
    }
    if (Layers.Num() < FMeshMaterial::MaxLayers && LUILibrary::Button("Add Surface", EUIButton::Secondary, EUIIcon::Plus))
    {
        AddSurface(Terrain);
    }
    LUILibrary::Tooltip("The images, color and name of each surface are under Layers in the terrain's details");
}

void WTerrainPanelWidget::AddSurface(FEntity Terrain)
{
    MTransactions& Transactions = Editor.GetTransactions();
    Transactions.Begin("Add Surface", EChangeSource::Editor);
    Transactions.Modify(Terrain);
    CTerrainComponent& Component = Terrain.EditComponent<CTerrainComponent>();
    FMaterialLayer Layer;
    Layer.Name = FString::Format("Surface {}", Component.Layers.Num() + 1);
    Component.Layers.Add(Layer);
    Data.Brush.Surface = Component.Layers.Num() - 1;
    Transactions.End();
    Editor.Select(Terrain);
}

void WTerrainPanelWidget::DrawPieces()
{
    const TArray<FTerrainPieceDesc>& Pieces = Editor.GetApplication().GetRegistries().GetRegistry<MTerrainPieceRegistry>().GetAll();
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
        LUILibrary::SectionLabel(Group);
        TArray<FUITool> Tools;
        TArray<FName> Ids;
        for (const FTerrainPieceDesc& Piece : Pieces)
        {
            if (Piece.Group == Group)
            {
                const bool bPlacing = LTerrainStrokesLibrary::IsOn(Editor) && Data.Piece == Piece.Id;
                Tools.Add(FUITool(Piece.Name, Piece.Description, Piece.Icon, bPlacing));
                Ids.Add(Piece.Id);
            }
        }
        if (const int32 Pressed = LUILibrary::Tools(FString::Format("Terrain.{}", Group), Tools); Pressed != IndexNone)
        {
            const bool bPlacing = Tools[Pressed].bOn;
            LTerrainStrokesLibrary::SetOn(Data, Editor, !bPlacing);
            Data.Piece = bPlacing ? FName() : Ids[Pressed];
        }
        LUILibrary::Space();
    }
    if (const FTerrainPieceDesc* const Placed = Editor.GetApplication().GetRegistries().GetRegistry<MTerrainPieceRegistry>().FindDesc(Data.Piece))
    {
        DrawChosen(Placed->Name, Placed->Description);
        LUILibrary::TextWrapped("Click the ground in the viewport to place it. Esc stops.", EUITone::Accent);
        LUILibrary::Space();
    }
    const FEntity Terrain = Tool.FindPainted();
    if (!Terrain.IsValid())
    {
        LUILibrary::TextWrapped("Select a terrain to see what changes its ground.", EUITone::Muted);
        return;
    }
    TArray<FEntity> Modifiers;
    LTerrainPiecesLibrary::GatherModifiers(Terrain, Modifiers);
    LUILibrary::SectionLabel("Modifiers");
    LUILibrary::Tooltip("What changes the ground without touching what brushes made. Each works on top of those above it");
    DrawOrder("Terrain.Modifiers", Modifiers);
    TArray<FEntity> Volumes;
    LTerrainPiecesLibrary::GatherVolumes(Terrain, Volumes);
    if (!Volumes.IsEmpty())
    {
        LUILibrary::Space();
        LUILibrary::SectionLabel("Caves and Arches");
        LUILibrary::Tooltip("What digs into the ground that the modifiers made, or adds to it. A pillar after a cave stands in it");
        DrawOrder("Terrain.Volumes", Volumes);
    }
}

void WTerrainPanelWidget::DrawOrder(FStringView Id, const TArray<FEntity>& Entities)
{
    if (Entities.IsEmpty())
    {
        LUILibrary::TextWrapped("None yet.", EUITone::Muted);
        return;
    }
    static constexpr FUIColumn Columns[] = {
        FUIColumn::Fixed("", 44.0f), FUIColumn::Stretched("Name"), FUIColumn::Fixed("", 28.0f), FUIColumn::Fixed("", 28.0f)};
    if (!LUILibrary::BeginTable(Id, Columns, LUILibrary::GetTableHeight(Entities.Num(), false), false))
    {
        return;
    }
    for (int32 Index = 0; Index < Entities.Num(); ++Index)
    {
        const FEntity Entity = Entities[Index];
        const MUIIdScope RowScope(FString::Format("{}", Entity.GetNumber()));
        LUILibrary::TableRow();
        LUILibrary::TableColumn();
        bool bActive = Entity.IsActiveSelf();
        if (LUILibrary::Switch(FString::Format("##Terrain.Active{}", Entity.GetNumber()), bActive))
        {
            FCommandArguments Arguments;
            Arguments.SetArgument("entity", LWorldCommandsLibrary::GetReference(Entity));
            Arguments.SetArgument("active", bActive ? "true" : "false");
            (void)Editor.RunCommand("entity.setActive", Arguments);
        }
        LUILibrary::TableColumn();
        if (LUILibrary::SelectableRow(FString::Format("Terrain.Modifier{}", Entity.GetNumber()), Editor.IsSelected(Entity)))
        {
            Editor.Select(Entity);
        }
        LUILibrary::Text(Entity.GetName(), bActive ? EUITone::Normal : EUITone::Faint);
        LUILibrary::TableColumn();
        if (Index > 0)
        {
            if (LUILibrary::IconButton(EUIIcon::ChevronUp, "Works before the one above, which then lies on top of it"))
            {
                MoveInOrder(Entities, Index, -1);
            }
        }
        LUILibrary::TableColumn();
        if (Index + 1 < Entities.Num())
        {
            if (LUILibrary::IconButton(EUIIcon::ChevronDown, "Works after the one below, on top of it"))
            {
                MoveInOrder(Entities, Index, 1);
            }
        }
    }
    LUILibrary::EndTable();
}

void WTerrainPanelWidget::MoveInOrder(const TArray<FEntity>& Entities, int32 Index, int32 Step)
{
    if (!Entities.IsValidIndex(Index + Step))
    {
        return;
    }
    TArray<FEntity> Order = Entities;
    Swap(Order[Index], Order[Index + Step]);
    MTransactions& Transactions = Editor.GetTransactions();
    Transactions.Begin(FString::Format("Reorder {}", Entities[Index].GetName()), EChangeSource::Editor);
    for (int32 Place = 0; Place < Order.Num(); ++Place)
    {
        // Numbered anew, as those with the same number follow the Outliner
        if (*LTerrainPiecesLibrary::FindOrder(Order[Place]) != Place)
        {
            Transactions.Modify(Order[Place]);
            *LTerrainPiecesLibrary::FindOrderToEdit(Order[Place]) = Place;
        }
    }
    Transactions.End();
}

FString WTerrainPanelWidget::GetSurfaceName(const TArray<FMaterialLayer>& Layers, int32 Index)
{
    return Layers[Index].Name.IsEmpty() ? FString::Format("Surface {}", Index + 1) : Layers[Index].Name;
}
