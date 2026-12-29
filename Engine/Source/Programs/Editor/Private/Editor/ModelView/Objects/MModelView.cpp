#include "Editor/ModelView/Objects/MModelView.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Meshes/Libraries/LMeshesLibrary.h"
#include "Assets/Objects/MAssetLoader.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/ViewportPanel/Libraries/LViewportDrawingLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportGizmoLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportMenusLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportNavigationLibrary.h"
#include "EditorFramework/Menus/Libraries/LMenusLibrary.h"
#include "EditorFramework/Menus/Widgets/WMenuListWidget.h"
#include "EditorFramework/Pictures/Widgets/WPicturesWidget.h"
#include "EditorFramework/Views/Libraries/LEditorViewsLibrary.h"
#include "Physics3D/Libraries/LPhysics3DDebugLibrary.h"
#include "Rendering/Assets/ATextureAsset.h"
#include "Rendering/Libraries/LDebugShapesLibrary.h"
#include "Rendering/Libraries/LRenderFramesLibrary.h"
#include "Rendering/Libraries/LRenderViewsLibrary.h"
#include "Rendering/Objects/MRenderer.h"
#include "Rendering/Registries/MRenderViewRegistry.h"
#include "Rendering/Subsystems/SRenderAssetsSubsystem.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Objects/MUIContext.h"
#include "UI/Widgets/WUICanvasWidget.h"
#include "World/Components/CStaticMeshComponent.h"
#include "World/Debug/Libraries/LDebugLinesLibrary.h"
#include "World/Debug/Registries/MDebugCategoryRegistry.h"
#include "World/Debug/Subsystems/SDebugDrawSubsystem.h"

// The side of a socket's point in pixels, and how far its axes reach
static constexpr float SocketPixels = 7.0f;
static constexpr float SocketAxisShare = 0.08f;

// The color of the sockets' points and names
static constexpr FColor SocketColor = FColor::FromHex(0xE58BD8);

// Behind the model, near black as the scene view's
static constexpr FColor BackgroundColor = FColor::FromHex(0x0B0D11);

MModelView::MModelView(MEditor& InEditor, bool bInSurface)
    : Editor(InEditor)
    , bSurface(bInSurface)
    , Painter(InEditor.GetApplication())
{
}

MModelView::~MModelView() = default;

void MModelView::Show(FAssetId Mesh, FAssetId Material)
{
    Shown = Mesh;
    Editor.GetApplication().GetSubsystem<SRenderAssetsSubsystem>().RequestMesh(Mesh);
    Editor.GetApplication().GetSubsystem<MAssetLoader>().RequestMeshData(Mesh);
    if (!World.IsValid())
    {
        View.GetPane().View.SwitchView(EEditorView::Perspective, View.GetPane().PictureSize);
    }
    World = MWorldPainter::MakeWorld(Mesh, Material);
}

TSharedPtr<const FMeshData> MModelView::FindMesh() const
{
    return Shown.IsValid() ? Editor.GetApplication().GetSubsystem<MAssetLoader>().FindMeshData(Shown) : nullptr;
}

void MModelView::Draw(FVector2 Size)
{
    const WUICanvasWidget Canvas("AssetViewerPicture", Size);
    BeginFrame(Size);
    bDrawn = true;
    if (bShowChecker)
    {
        WPicturesWidget::DrawChecker(Canvas, FVector2::Zero(), Size);
    }
    if (Picture.IsValid())
    {
        Canvas.Image(Picture->GetUITextureId(), FVector2::Zero(), Size);
    }

    // The sockets' names over it
    if (FindMesh().IsValid())
    {
        LDebugShapesLibrary::DrawTexts(Shapes, TOptional<FCameraView>(View.GetPane().View.GetCameraView()), Canvas,
            Editor.GetApplication().GetUI().GetToolFont(EUIFont::MonoSmall));
    }
    else
    {
        Canvas.Text(FVector2(LUILibrary::Scaled(8.0f), LUILibrary::Scaled(6.0f)), "reading\xE2\x80\xA6", LUILibrary::GetStyle().Colors.TextFaint);
    }
    HandleMouse(Canvas);
}

void MModelView::BeginFrame(FVector2 Size)
{
    View.Density = LUILibrary::GetPixelDensity();
    View.GetPane().PictureSize = Size * View.Density;
    View.GetPane().View.Advance(LViewportNavigationLibrary::GetFrameSeconds(Editor));
    const TSharedPtr<const FMeshData> Mesh = FindMesh();
    const FVector MeshSize = Mesh.IsValid() ? Mesh->BoundsMax - Mesh->BoundsMin : FittedSize;
    if (MeshSize != FittedSize && Fit(false))
    {
        FittedSize = MeshSize;
    }
    Shapes = Mesh.IsValid() ? MakeShapes(*Mesh) : TArray<FDebugShape>();
}

bool MModelView::Fit(bool bSmooth)
{
    const TSharedPtr<const FMeshData> Mesh = FindMesh();
    const FVector2 PictureSize = View.GetPane().PictureSize;
    if (!Mesh.IsValid() || PictureSize.X < 1.0f || PictureSize.Y < 1.0f)
    {
        return false;
    }
    View.GetPane().View.Frame(Mesh->BoundsMin, Mesh->BoundsMax, PictureSize, bSmooth);
    return true;
}

TArray<FDebugShape> MModelView::MakeShapes(const FMeshData& Mesh) const
{
    TArray<FDebugShape> Made;
    if (const SDebugDrawSubsystem* const Debug = Editor.GetDebugDraw(); Debug != nullptr && Debug->IsShown(MDebugCategoryRegistry::Colliders))
    {
        const FDebugCategory* const Category = Debug->FindCategory(MDebugCategoryRegistry::Colliders);
        LPhysics3DDebugLibrary::AddMeshDataCollision(Mesh, FTransform(), Category != nullptr ? Category->Color : FColor::White(), Made);
    }

    // Each socket: a point on top with its axes, and its name a little above it
    if (bShowSockets && !bSurface)
    {
        const FVector Size = Mesh.BoundsMax - Mesh.BoundsMin;
        const float Reach = LMathLibrary::Max(LMathLibrary::Max(Size.X, Size.Y), LMathLibrary::Max(Size.Z, 1.0f)) * SocketAxisShare;
        for (int32 Index = 0; Index < Mesh.Nodes.Num(); ++Index)
        {
            if (!Mesh.Nodes[Index].bSocket)
            {
                continue;
            }
            const FTransform Place = LMeshesLibrary::GetNodeTransform(Mesh, Index);
            FDebugShape Point;
            Point.Type = EDebugShape::Point3D;
            Point.From = Place.Location;
            Point.Thickness = SocketPixels;
            Point.bOnTop = true;
            Point.Color = SocketColor;
            Made.Add(MoveTemp(Point));
            const FVector Axes[] = {FVector::Forward(), FVector::Right(), FVector::Up()};
            for (int32 Axis = 0; Axis < 3; ++Axis)
            {
                LDebugLinesLibrary::AddLine(Made, LViewportGizmoLibrary::GetAxisColor(Axis), Place.Location,
                    Place.Location + Place.Rotation.RotateVector(Axes[Axis]) * Reach);
            }
            FDebugShape Name;
            Name.Type = EDebugShape::Text;
            Name.From = Place.Location + FVector::Up() * (Reach * 0.5f);
            Name.Text = Mesh.Nodes[Index].Name;
            Name.Color = SocketColor;
            Made.Add(MoveTemp(Name));
        }
    }

    // The box around the full mesh
    if (bShowBounds)
    {
        LDebugLinesLibrary::AddBox(Made, LUILibrary::GetStyle().Colors.TextMuted, (Mesh.BoundsMin + Mesh.BoundsMax) * 0.5f,
            Mesh.BoundsMax - Mesh.BoundsMin, FQuat::Identity());
    }
    return Made;
}

void MModelView::HandleMouse(const WUICanvasWidget& Canvas)
{
    // The mouse moves the view; F over the picture fits the model again and runs no command
    FViewportInput Input = LViewportNavigationLibrary::ReadInput(Canvas, Editor);
    Input.bAlt = true;
    if (Input.bDraggingLeft || Input.bDraggingRight || Input.bDraggingMiddle)
    {
        LUILibrary::HoldShortcuts();
    }
    if (Canvas.IsHovered())
    {
        LUILibrary::HoldShortcut("F");
    }
    if (World.IsValid())
    {
        LViewportNavigationLibrary::Navigate(View, Editor, *World, Input);
    }
    if (Canvas.IsHovered() && LUILibrary::IsShortcutPressed("F"))
    {
        (void)Fit(true);
    }
    LViewportNavigationLibrary::HoldMouse(View, Editor, Input);
}

void MModelView::DrawShowMenu()
{
    // The view's own things, each named by the value its item runs with
    const EViewportAction Toggle = EViewportAction::ToggleShow;
    TArray<FMenuItem> Items = {
        LMenusLibrary::Action("Grid", Toggle, bShowGrid, true, "grid"),
        LMenusLibrary::Action("Bounds", Toggle, bShowBounds, true, "bounds"),
        bSurface ? LMenusLibrary::Action("Checker", Toggle, bShowChecker, true, "checker")
                 : LMenusLibrary::Action("Sockets", Toggle, bShowSockets, true, "sockets"),
    };
    Items.Add(LMenusLibrary::SubmenuBegin("View Mode"));
    Items.Append(LViewportMenusLibrary::BuildModeMenu(Editor));
    Items.Add(LMenusLibrary::SubmenuEnd());
    LViewportMenusLibrary::AddDebugItems(Items, Editor);
    WMenuListWidget::DrawAndRun(Items, [this](const FMenuItem& Item, const FMenuChoice&) { return RunItem(Item); });
}

TResult<FString> MModelView::RunItem(const FMenuItem& Item)
{
    // The view's own things last only while the tab is open
    if (Item.Type == EMenuItemType::Action && Item.Action == static_cast<int32>(EViewportAction::ToggleShow))
    {
        if (bool* const Switched = FindToggle(Item.Value))
        {
            *Switched = !*Switched;
        }
        return FString();
    }
    return LViewportMenusLibrary::RunMenuItem(View, Editor, Item);
}

bool* MModelView::FindToggle(FStringView Name)
{
    struct FToggle
    {
        FStringView Name;
        bool* Value;
    };
    const FToggle Toggles[] = {{"grid", &bShowGrid}, {"bounds", &bShowBounds}, {"sockets", &bShowSockets}, {"checker", &bShowChecker}};
    for (const FToggle& Each : Toggles)
    {
        if (Each.Name == Name)
        {
            return Each.Value;
        }
    }
    return nullptr;
}

void MModelView::Render(MRenderer& Renderer)
{
    const FViewportPane& Pane = View.GetPane();
    const FVector2 PictureSize = FVector2(LMathLibrary::Floor(Pane.PictureSize.X), LMathLibrary::Floor(Pane.PictureSize.Y));
    if (!bDrawn || !World.IsValid() || PictureSize.X < 1.0f || PictureSize.Y < 1.0f)
    {
        return;
    }
    bDrawn = false;

    // The world has no light of its own, so it gets the fixed sun and sky, or the light and air of the open scene without its effects
    const FRenderViewDesc& Mode = Editor.GetApplication().GetRegistries().GetRegistry<MRenderViewRegistry>().FindMode(LViewportMenusLibrary::GetMode(Editor));
    FRenderFrame Frame = LEditorViewsLibrary::MakeFrame(*World, Pane.View, Pane.PictureSize, Mode);
    if (bSceneLight)
    {
        TArray<FRenderParticles> Own = MoveTemp(Frame.Scene.Particles);
        (void)LRenderFramesLibrary::AddLights(Editor.GetShownWorld(), Frame.Scene);
        Frame.Scene.Particles = MoveTemp(Own);
    }
    Frame.DebugShapes = Shapes;
    if (bShowGrid)
    {
        Frame.Grid = LViewportDrawingLibrary::MakeGrid(View, *World, LUILibrary::GetStyle().Colors.TextFaint);
    }
    const FColor Background = bShowChecker ? FColor::Transparent() : LRenderViewsLibrary::GetBackground(Mode.Output, BackgroundColor);
    (void)Painter.Draw(Renderer, Picture, PictureSize, *World, Frame, Background);
}
