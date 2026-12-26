#include "BlockoutEditor/BlockoutPanel/Widgets/WBlockoutPanelWidget.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Blockout/Components/CBlockoutMeshComponent.h"
#include "Blockout/Libraries/LBlockoutSolidsLibrary.h"
#include "BlockoutEditor/BlockoutPanel/Libraries/LBlockoutDraftsLibrary.h"
#include "BlockoutEditor/BlockoutPanel/Libraries/LBlockoutEditsLibrary.h"
#include "BlockoutEditor/BlockoutPanel/Tools/MBlockoutTool.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "EditorFramework/Properties/Widgets/WPropertyGridWidget.h"
#include "UI/Libraries/LUILibrary.h"
#include "World/Objects/MWorld.h"

WBlockoutPanelWidget::WBlockoutPanelWidget(IEditorContext& InEditor, FBlockoutPanelData& InData, MBlockoutTool& InTool)
    : Editor(InEditor), Data(InData), Tool(InTool)
{
}

void WBlockoutPanelWidget::Draw()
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

void WBlockoutPanelWidget::DrawForms()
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
            Tool.SetForm(*Types[Pressed]);
        }
        const EBlockoutAction Action = bForm ? EBlockoutAction::Shape : EBlockoutAction::Outline;
        Tool.SetAction(Forms[Pressed].bOn ? EBlockoutAction::Select : Action);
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

void WBlockoutPanelWidget::DrawParts()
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
        Tool.SetAction(EBlockoutAction::Select);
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
        Tool.SetAction(bSlice ? EBlockoutAction::Select : EBlockoutAction::Slice);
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

FStringView WBlockoutPanelWidget::GetHint() const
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
