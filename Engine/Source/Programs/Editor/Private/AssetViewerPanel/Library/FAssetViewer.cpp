#include "AssetViewerPanel/Library/FAssetViewer.h"

#include "Application/MApplication.h"
#include "Assets/MAssetLoader.h"
#include "Assets/MAssetManager.h"
#include "Assets/MAssetRegistry.h"
#include "Commands/Library/FAssetCommands.h"
#include "Commands/MCommands.h"
#include "Components/Data/Components.h"
#include "ContentBrowserPanel/Library/FContentBrowser.h"
#include "Debug/MDebugDraw.h"
#include "FileSystem/Library/FPath.h"
#include "MEditor.h"
#include "Meshes/Library/FMeshes.h"
#include "Physics3D/Debug/FPhysics3DDebug.h"
#include "Rendering/Library/FRenderViews.h"
#include "Scenes/MSceneDocument.h"
#include "UI/MUIContext.h"
#include "ViewportPanel/Library/FViewport.h"
#include "ViewportPanel/Library/FViewportGizmo.h"
#include "ViewportPanel/Library/FViewportNavigation.h"
#include "ViewportPanel/Library/FViewportScene.h"

// The side of a socket's point, in pixels, and how far its axes reach, as a share of the mesh's largest side
static constexpr float SocketPixels = 7.0f;
static constexpr float SocketAxisShare = 0.08f;

// The color of the mesh's box
static constexpr FColor BoundsColor = FColor::FromHex(0x8F96A3);

void FAssetViewer::Start(FAssetViewerData& Data, MEditor& Editor)
{
    // A viewer shows one thing; its box is on only when asked
    Data.View.bShowBounds = false;
    Editor.GetCommands().Register({
        .Id = "asset.view",
        .Title = "View Asset",
        .Category = "Asset",
        .Description = "Opens a mesh in the Asset Viewer, on its own: its collision, sockets and box, and what its file holds.",
        .Inputs = {{.Name = "asset", .Type = "asset id or path", .bRequired = true, .Description = "The asset's id, or its path in Content such as Meshes/Rover.glb"}},
        .Run = [&Data, &Editor](const MCommandArguments& Arguments) -> TResult<FCommandResult>
        {
            const FString* const Asset = Arguments.Find("asset");
            return Open(Data, Editor, Asset != nullptr ? FStringView(*Asset) : FStringView());
        },
    });
}

void FAssetViewer::Stop(FAssetViewerData& Data, MEditor& Editor)
{
    Editor.GetCommands().Unregister("asset.view");
    Data.Preview.Reset();
}

TResult<FCommandResult> FAssetViewer::Open(FAssetViewerData& Data, MEditor& Editor, FStringView Asset)
{
    const TResult<FAssetEntry> Found = FAssetCommands::FindAsset(Asset, Editor.GetApplication().GetAssets().GetRegistry());
    if (Found.IsError())
    {
        return Found.GetError();
    }
    const FAssetEntry& Entry = Found.GetValue();
    if (Entry.Type != EAssetType::Mesh)
    {
        return MakeError("{} is not a mesh: the Asset Viewer shows meshes.", FPath::GetFileName(Entry.SourcePath));
    }

    // A world of its own with only the mesh, read for its collision, sockets and report
    Data.Asset = Entry.Id;
    Data.Preview = MakePreview(Entry.Id, FPath::GetBaseFileName(Entry.SourcePath));
    Editor.GetApplication().GetAssets().RequestMesh(Entry.Id);
    Editor.GetApplication().GetAssets().GetLoader().RequestMeshData(Entry.Id);
    Data.bFramed = false;
    Data.bShowWarnings = false;
    Data.View.View.SwitchView(EEditorView::Perspective, Data.View.PictureSize);
    Editor.GetApplication().GetUI().FocusPanel(PanelId);
    return FCommandResult{.Message = FString::Format("Viewing {}.", FPath::GetFileName(Entry.SourcePath))};
}

TUniquePtr<MWorld> FAssetViewer::MakePreview(FAssetId Mesh, FStringView Name)
{
    TUniquePtr<MWorld> Preview = MWorld::Create();
    const MEntity Entity = Preview->CreateEntity(Name);
    Entity.Add<FTransformComponent>({});
    Entity.Add<FStaticMeshComponent>({.Mesh = Mesh});
    Preview->RefreshTransforms();
    return Preview;
}

void FAssetViewer::BeginFrame(FAssetViewerData& Data, MEditor& Editor, FVector2 Size, float Density)
{
    Data.View.PictureSize = Size * Density;
    Data.View.Density = Density;
    Data.View.View.Advance(FViewportNavigation::GetFrameSeconds(Editor));
    if (!Data.bFramed)
    {
        Data.bFramed = FrameMesh(Data, Editor, false);
    }
    const TSharedPtr<const FMeshData> Mesh = FindMesh(Data, Editor);
    const MDebugDraw* const Debug = Editor.GetApplication().GetSession().GetSubsystem<MDebugDraw>();
    Data.Shapes = Mesh.IsValid() ? GetShapes(*Mesh, Debug, Data.View.bShowBounds) : TArray<FDebugShape>();
}

void FAssetViewer::HandleInput(FAssetViewerData& Data, MEditor& Editor, const FViewportInput& Input, bool bFrame)
{
    if (!Data.Preview.IsValid())
    {
        return;
    }
    FViewportNavigation::Navigate(Data.View, Editor, *Data.Preview, Input);
    if (bFrame)
    {
        (void)FrameMesh(Data, Editor, true);
    }
}

bool FAssetViewer::FrameMesh(FAssetViewerData& Data, MEditor& Editor, bool bSmooth)
{
    const TSharedPtr<const FMeshData> Mesh = FindMesh(Data, Editor);
    const FVector2 PictureSize = Data.View.PictureSize;
    if (!Mesh.IsValid() || PictureSize.X < 1.0f || PictureSize.Y < 1.0f)
    {
        return false;
    }
    Data.View.View.Frame(Mesh->BoundsMin, Mesh->BoundsMax, PictureSize, bSmooth);
    return true;
}

TSharedPtr<const FMeshData> FAssetViewer::FindMesh(const FAssetViewerData& Data, MEditor& Editor)
{
    return Data.Asset.IsValid() ? Editor.GetApplication().GetAssets().GetLoader().FindMeshData(Data.Asset) : nullptr;
}

TArray<FDebugShape> FAssetViewer::GetShapes(const FMeshData& Mesh, const MDebugDraw* Debug, bool bBounds)
{
    TArray<FDebugShape> Shapes;
    const auto ColorOf = [Debug](FStringView Name)
    {
        const FDebugCategory* const Category = Debug != nullptr ? Debug->FindCategory(Name) : nullptr;
        return Category != nullptr ? Category->Color : FColor::White();
    };
    const auto AddLine = [&Shapes](const FVector& From, const FVector& To, FColor Color)
    {
        Shapes.Add({.Kind = EDebugShape::Line3D, .From = From, .To = To, .Color = Color});
    };
    if (Debug != nullptr && Debug->IsShown(FPhysics3DDebug::Colliders))
    {
        FPhysics3DDebug::AddMeshCollision(Mesh, FTransform(), ColorOf(FPhysics3DDebug::Colliders), Shapes);
    }

    // Each socket: a point on top, with its axes
    if (Debug != nullptr && Debug->IsShown(FRenderViews::SocketsCategory))
    {
        const FVector Size = Mesh.BoundsMax - Mesh.BoundsMin;
        const float Reach = FMath::Max(FMath::Max(Size.X, Size.Y), FMath::Max(Size.Z, 1.0f)) * SocketAxisShare;
        const FColor Color = ColorOf(FRenderViews::SocketsCategory);
        for (int32 Index = 0; Index < Mesh.Nodes.Num(); ++Index)
        {
            if (!Mesh.Nodes[Index].bSocket)
            {
                continue;
            }
            const FTransform Place = FMeshes::GetNodeTransform(Mesh, Index);
            Shapes.Add({.Kind = EDebugShape::Point3D, .From = Place.Location, .Thickness = SocketPixels, .bOnTop = true, .Color = Color});
            const FVector Axes[] = {FVector::Forward(), FVector::Right(), FVector::Up()};
            for (int32 Axis = 0; Axis < 3; ++Axis)
            {
                AddLine(Place.Location, Place.Location + Place.Rotation.RotateVector(Axes[Axis]) * Reach, FViewportGizmo::GetAxisColor(Axis));
            }
        }
    }

    // The box around the full mesh
    if (bBounds)
    {
        const FVector& Min = Mesh.BoundsMin;
        const FVector& Max = Mesh.BoundsMax;
        for (int32 Corner = 0; Corner < 8; ++Corner)
        {
            const FVector From{(Corner & 1) != 0 ? Max.X : Min.X, (Corner & 2) != 0 ? Max.Y : Min.Y, (Corner & 4) != 0 ? Max.Z : Min.Z};
            for (const int32 Bit : {1, 2, 4})
            {
                if ((Corner & Bit) == 0)
                {
                    const int32 Other = Corner | Bit;
                    AddLine(From, {(Other & 1) != 0 ? Max.X : Min.X, (Other & 2) != 0 ? Max.Y : Min.Y, (Other & 4) != 0 ? Max.Z : Min.Z}, BoundsColor);
                }
            }
        }
    }
    return Shapes;
}

TArray<FOverlayText> FAssetViewer::GetSocketLabels(const FAssetViewerData& Data, const FMeshData& Mesh, FColor Color)
{
    TArray<FOverlayText> Labels;
    for (int32 Index = 0; Index < Mesh.Nodes.Num(); ++Index)
    {
        if (!Mesh.Nodes[Index].bSocket)
        {
            continue;
        }
        const FCameraPoint Point = Data.View.View.Project(FMeshes::GetNodeTransform(Mesh, Index).Location, Data.View.PictureSize);
        if (Point.Depth > 0.0f)
        {
            Labels.Add({.Position = Point.Screen / Data.View.Density, .Text = Mesh.Nodes[Index].Name, .Color = Color});
        }
    }
    return Labels;
}

FRenderFrame FAssetViewer::MakeFrame(FAssetViewerData& Data, MEditor& Editor, ESceneViewMode Mode)
{
    // The edit world's light, so the mesh looks as it will in the scene
    FRenderFrame Frame = FViewportScene::MakeFrame(Editor.GetScene().GetWorld(), Data.View.View, Data.View.PictureSize, Mode);
    if (Data.Preview.IsValid())
    {
        Frame.Meshes = FViewportScene::GatherMeshes(Editor, *Data.Preview, false);
    }
    Frame.DebugShapes = Data.Shapes;
    return Frame;
}

FString FAssetViewer::Describe(const FMeshData& Mesh)
{
    FString Text = FContentBrowser::DescribeMesh(Mesh);
    Text += Mesh.Collision.IsEmpty() ? FString("\nno collision pieces: a static body collides on its triangles; a hull built when a dynamic body uses it")
                                     : FString::Format("\ncollision: the art's {} {}", Mesh.Collision.Num(), Mesh.Collision.Num() == 1 ? "piece" : "pieces");
    return Text;
}

TArray<FMenuItem> FAssetViewer::BuildShowMenu(const FAssetViewerData& Data, MEditor& Editor)
{
    // The viewport's menu, with only its Grid and Bounds of the things it shows
    TArray<FMenuItem> Items;
    for (FMenuItem& Item : FViewport::BuildShowMenu(Data.View, Editor))
    {
        const bool bShowItem = Item.Kind == EMenuItemKind::Action && Item.Action == static_cast<int32>(EViewportAction::ToggleShow);
        if (!bShowItem || Item.Value == "Grid" || Item.Value == "Bounds")
        {
            Items.Add(MoveTemp(Item));
        }
    }
    return Items;
}

FMenus::FRunResult FAssetViewer::RunMenuItem(FAssetViewerData& Data, MEditor& Editor, const FMenuItem& Item, const FMenuChoice& Choice)
{
    // Grid and Bounds are the viewer's own, and are not kept with the viewport's
    if (Item.Kind == EMenuItemKind::Action && Item.Action == static_cast<int32>(EViewportAction::ToggleShow))
    {
        bool& bShown = Item.Value == "Grid" ? Data.View.bShowGrid : Data.View.bShowBounds;
        bShown = !bShown;
        return {};
    }
    return FViewport::RunMenuItem(Data.View, Editor, Item, Choice);
}

FString FAssetViewer::GetTitle(const FAssetViewerData& Data, MEditor& Editor)
{
    const FAssetEntry* const Entry = Data.Asset.IsValid() ? Editor.GetApplication().GetAssets().GetRegistry().Find(Data.Asset) : nullptr;
    return Entry != nullptr ? FPath::GetFileName(Entry->SourcePath) : FString();
}
