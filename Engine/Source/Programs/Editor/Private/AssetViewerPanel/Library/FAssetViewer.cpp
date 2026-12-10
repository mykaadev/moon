#include "AssetViewerPanel/Library/FAssetViewer.h"

#include "Application/MApplication.h"
#include "Assets/MAssetLoader.h"
#include "Assets/MAssetRegistry.h"
#include "Commands/MCommands.h"
#include "Components/Data/Components.h"
#include "Debug/Library/FDebugLines.h"
#include "Debug/MDebugDraw.h"
#include "MEditor.h"
#include "Meshes/Library/FMeshes.h"
#include "Physics3D/Debug/FPhysics3DDebug.h"
#include "Rendering/MRenderAssets.h"
#include "SceneEditing/MSceneDocument.h"
#include "UI/MUIContext.h"
#include "ViewportPanel/Library/FViewport.h"
#include "ViewportPanel/Library/FViewportDrawing.h"
#include "ViewportPanel/Library/FViewportGizmo.h"
#include "ViewportPanel/Library/FViewportMenus.h"
#include "ViewportPanel/Library/FViewportNavigation.h"
#include "ViewportPanel/Library/FViewportScene.h"

// The side of a socket's point, in pixels, and how far its axes reach, as a share of the mesh's largest side
static constexpr float SocketPixels = 7.0f;
static constexpr float SocketAxisShare = 0.08f;

// The color of the mesh's box, and of the sockets' points and names
static constexpr FColor BoundsColor = FColor::FromHex(0x8F96A3);
static constexpr FColor SocketColor = FColor::FromHex(0xE58BD8);

void FAssetViewer::Start(FAssetViewerData& Data, MEditor& Editor)
{
    Editor.GetCommands().Register({
        .Id = "asset.view",
        .Title = "View Asset",
        .Category = "Asset",
        .Description =
            "Opens a mesh in the Asset Viewer, on its own: its collision, sockets and box, and what its file holds.",
        .Inputs = {{.Name = "asset",
            .Type = "asset",
            .bRequired = true,
            .Description = "The mesh's name, its path in Content such as Meshes/Rover, or its id"}},
        .Run = [&Data, &Editor](const MCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        const FString* const Asset = Arguments.Find("asset");
        return Open(Data, Editor, Asset != nullptr ? FStringView(*Asset) : FStringView());
    },
    });
}

void FAssetViewer::Stop(FAssetViewerData& Data)
{
    Data.Preview.Reset();
}

TResult<FCommandResult> FAssetViewer::Open(FAssetViewerData& Data, MEditor& Editor, FStringView Asset)
{
    const TResult<FAssetEntry> Found = Editor.GetApplication().GetAssetRegistry().Resolve(Asset, EAssetType::Mesh);
    ENGINE_RETURN_IF_ERROR(Found);
    const FAssetEntry& Entry = Found.GetValue();

    // A world of its own with only the mesh, read for its collision, sockets and report
    Data.Asset = Entry.Id;
    Data.Preview = MakePreview(Entry.Id, MAssetRegistry::GetDisplayName(Entry));
    Editor.GetApplication().GetRenderAssets().RequestMesh(Entry.Id);
    Editor.GetApplication().GetRenderAssets().GetLoader().RequestMeshData(Entry.Id);
    Data.bFramed = false;

    // The mesh shows in perspective from above and aside, the view's own angles, until the user turns it
    if (FEditorViewPose Pose = Data.View.GetPane().View.GetPose(); Pose.IsOrthographic())
    {
        Pose.View = EEditorView::Perspective;
        Data.View.GetPane().View.MoveTo(Pose);
    }
    Editor.GetApplication().GetUI().FocusPanel(PanelId);
    return FCommandResult{.Message = FString::Format("Viewing {}.", MAssetRegistry::GetDisplayName(Entry))};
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
    Data.View.GetPane().PictureSize = Size * Density;
    Data.View.Density = Density;
    Data.View.GetPane().View.Advance(FViewportNavigation::GetFrameSeconds(Editor));
    if (!Data.bFramed)
    {
        Data.bFramed = FrameMesh(Data, Editor, false);
    }
    const TSharedPtr<const FMeshData> Mesh = FindMesh(Data, Editor);
    const MDebugDraw* const Debug = Editor.GetDebugDraw();
    Data.Shapes = Mesh.IsValid() ? GetShapes(*Mesh, Debug, Data.bShowSockets, Data.bShowBounds) : TArray<FDebugShape>();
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
    const FVector2 PictureSize = Data.View.GetPane().PictureSize;
    if (!Mesh.IsValid() || PictureSize.X < 1.0f || PictureSize.Y < 1.0f)
    {
        return false;
    }
    Data.View.GetPane().View.Frame(Mesh->BoundsMin, Mesh->BoundsMax, PictureSize, bSmooth);
    return true;
}

TSharedPtr<const FMeshData> FAssetViewer::FindMesh(const FAssetViewerData& Data, MEditor& Editor)
{
    return Data.Asset.IsValid() ? Editor.GetApplication().GetRenderAssets().GetLoader().FindMeshData(Data.Asset) : nullptr;
}

TArray<FDebugShape> FAssetViewer::GetShapes(const FMeshData& Mesh, const MDebugDraw* Debug, bool bSockets, bool bBounds)
{
    TArray<FDebugShape> Shapes;
    if (Debug != nullptr && Debug->IsShown(FPhysics3DDebug::Colliders))
    {
        const FDebugCategory* const Category = Debug->FindCategory(FPhysics3DDebug::Colliders);
        FPhysics3DDebug::AddMeshDataCollision(Mesh, FTransform(), Category != nullptr ? Category->Color : FColor::White(), Shapes);
    }

    // Each socket: a point on top with its axes, and its name a little above it
    if (bSockets)
    {
        const FVector Size = Mesh.BoundsMax - Mesh.BoundsMin;
        const float Reach = FMath::Max(FMath::Max(Size.X, Size.Y), FMath::Max(Size.Z, 1.0f)) * SocketAxisShare;
        for (int32 Index = 0; Index < Mesh.Nodes.Num(); ++Index)
        {
            if (!Mesh.Nodes[Index].bSocket)
            {
                continue;
            }
            const FTransform Place = FMeshes::GetNodeTransform(Mesh, Index);
            Shapes.Add({.Kind = EDebugShape::Point3D,
                .From = Place.Location,
                .Thickness = SocketPixels,
                .bOnTop = true,
                .Color = SocketColor});
            const FVector Axes[] = {FVector::Forward(), FVector::Right(), FVector::Up()};
            for (int32 Axis = 0; Axis < 3; ++Axis)
            {
                Shapes.Add({.Kind = EDebugShape::Line3D,
                    .From = Place.Location,
                    .To = Place.Location + Place.Rotation.RotateVector(Axes[Axis]) * Reach,
                    .Color = FViewportGizmo::GetAxisColor(Axis)});
            }
            Shapes.Add({.Kind = EDebugShape::Text,
                .From = Place.Location + FVector::Up() * (Reach * 0.5f),
                .Text = Mesh.Nodes[Index].Name,
                .Color = SocketColor});
        }
    }

    // The box around the full mesh
    if (bBounds)
    {
        FDebugLines::AddBox(Shapes, BoundsColor, (Mesh.BoundsMin + Mesh.BoundsMax) * 0.5f,
            Mesh.BoundsMax - Mesh.BoundsMin, FQuat::Identity());
    }
    return Shapes;
}

FRenderFrame FAssetViewer::MakeFrame(FAssetViewerData& Data, MEditor& Editor, ESceneViewMode Mode, FColor GridColor)
{
    // The edit world's light, so the mesh looks as it will in the scene
    FRenderFrame Frame = FViewportScene::MakeFrame(Editor.GetActiveFile().GetWorld(), Data.View.GetPane().View, Data.View.GetPane().PictureSize, Mode);
    Frame.DebugShapes = Data.Shapes;
    if (Data.bShowGrid && Data.Preview.IsValid())
    {
        Frame.DebugShapes.Append(FViewportDrawing::GetGridLines(Data.View, FScenePlane::Of(*Data.Preview), GridColor));
    }
    return Frame;
}

TArray<FMenuItem> FAssetViewer::BuildShowMenu(const FAssetViewerData& Data, MEditor& Editor)
{
    // The viewer's own things, each named by the value its item runs with
    const EViewportAction Toggle = EViewportAction::ToggleShow;
    TArray<FMenuItem> Items = {
        FMenus::Action("Grid", Toggle, Data.bShowGrid, true, "grid"),
        FMenus::Action("Bounds", Toggle, Data.bShowBounds, true, "bounds"),
        FMenus::Action("Sockets", Toggle, Data.bShowSockets, true, "sockets"),
    };
    FViewportMenus::AddDebugItems(Items, Editor);
    return Items;
}

FRunResult FAssetViewer::RunMenuItem(FAssetViewerData& Data, MEditor& Editor, const FMenuItem& Item)
{
    // The viewer's own things last only while the editor runs
    if (Item.Kind == EMenuItemKind::Action && Item.Action == static_cast<int32>(EViewportAction::ToggleShow))
    {
        bool* const Shown = Item.Value == "grid"
            ? &Data.bShowGrid
            : (Item.Value == "bounds" ? &Data.bShowBounds : (Item.Value == "sockets" ? &Data.bShowSockets : nullptr));
        if (Shown != nullptr)
        {
            *Shown = !*Shown;
        }
        return {};
    }
    return FViewportMenus::RunMenuItem(Data.View, Editor, Item);
}

FString FAssetViewer::GetTitle(const FAssetViewerData& Data, MEditor& Editor)
{
    const FAssetEntry* const Entry = Data.Asset.IsValid() ? Editor.GetApplication().GetAssetRegistry().Find(Data.Asset) : nullptr;
    return Entry != nullptr ? MAssetRegistry::GetDisplayName(*Entry) : FString();
}
