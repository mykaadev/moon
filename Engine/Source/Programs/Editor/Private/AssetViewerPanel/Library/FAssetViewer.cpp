#include "AssetViewerPanel/Library/FAssetViewer.h"

#include "Application/MApplication.h"
#include "AssetEditors/UI/SAssetFields.h"
#include "AssetImport/Library/FCook.h"
#include "Assets/FAssetsAssetTypes.h"
#include "Assets/Library/FAssetFile.h"
#include "Assets/Library/FCookedFile.h"
#include "Assets/MAssetLoader.h"
#include "Assets/MAssetRegistry.h"
#include "Audio/FAudioAssetTypes.h"
#include "Audio/MSound.h"
#include "Commands/Library/FAssetCommands.h"
#include "Common/Library/FAssetMetaEdits.h"
#include "Common/Library/FEditorText.h"
#include "Components/Data/Components.h"
#include "Debug/Library/FDebugLines.h"
#include "Debug/MDebugCategories.h"
#include "Debug/MDebugDraw.h"
#include "EditorRegistries/MAssetEditors.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Jobs/MJobSystem.h"
#include "MEditor.h"
#include "Materials/Library/FMaterials.h"
#include "Meshes/Library/FMeshes.h"
#include "Physics3D/Library/FPhysics3DDebug.h"
#include "Platform/Library/FPlatformShell.h"
#include "Rendering/Library/FRenderFrames.h"
#include "Rendering/MRenderAssets.h"
#include "Rendering/MTexture.h"
#include "SceneEditing/MSceneDocument.h"
#include "Scenes/Library/FScene.h"
#include "Tasks/Library/FEditorTasks.h"
#include "Thumbnails/Library/FAssetThumbnails.h"
#include "Transactions/Library/FFileEdits.h"
#include "Transactions/MTransactions.h"
#include "UI/MUIContext.h"
#include "UI/Widgets/SUI.h"
#include "ViewportPanel/Library/FViewport.h"
#include "ViewportPanel/Library/FViewportDrawing.h"
#include "ViewportPanel/Library/FViewportGizmo.h"
#include "ViewportPanel/Library/FViewportMenus.h"
#include "ViewportPanel/Library/FViewportNavigation.h"
#include "ViewportPanel/Library/FViewportScene.h"

// The side of a socket's point in pixels, and how far its axes reach
static constexpr float SocketPixels = 7.0f;
static constexpr float SocketAxisShare = 0.08f;

// Half the size of the shapes a material is shown on, in centimeters
static constexpr float ShapeRadius = 100.0f;

// The sizes of a mesh's longest side that need no question, in centimeters: 2 cm to 100 m
static constexpr float SmallestUsual = 2.0f;
static constexpr float LargestUsual = 10000.0f;

// The color of the sockets' points and names
static constexpr FColor SocketColor = FColor::FromHex(0xE58BD8);

// Each collision shape's name, alone and many, in the order of its types
static constexpr FStringView ShapeNames[] = {"box", "sphere", "capsule", "hull"};
static constexpr FStringView ShapePluralNames[] = {"boxes", "spheres", "capsules", "hulls"};
static constexpr int32 ShapeTypes = GetArrayCount(ShapeNames);
static_assert(GetArrayCount(ShapePluralNames) == ShapeTypes && static_cast<int32>(EMeshCollisionShape::Hull) == ShapeTypes - 1);

// The preview's background, near black as the scene view's
static constexpr FColor BackgroundColor = FColor::FromHex(0x0B0D11);

void FAssetViewer::Stop(FAssetViewerData& Data, MEditor& Editor)
{
    // A change of what was shown until now is kept
    if (Data.bMaterialChanged)
    {
        (void)SaveMaterial(Data, Editor);
    }
    if (Data.bImportChanged)
    {
        (void)SaveImport(Data, Editor);
    }
    if (Data.AssetEditor.IsValid() && Data.AssetEditor->HasChange())
    {
        (void)Data.AssetEditor->Save();
    }
    Data.Preview.Reset();
    Data.AssetEditor.Reset();
}

void FAssetViewer::Open(FAssetViewerData& Data, MEditor& Editor, const FAssetEntry& Entry)
{
    // The asset with its file size and referrers; a mesh in its own world, a material on a ball
    const FString Name = MAssetRegistry::GetDisplayName(Entry);
    Data.Asset = Entry.Id;
    Data.Type = Entry.Type;
    Data.Fields.bReadOnly = MAssetRegistry::CheckCanChange(Entry).IsError();
    Data.FileBytes = FFileSystem::GetFileSize(Entry.File);
    Data.Users = FAssetCommands::FindUsers(Entry.Id, Editor.GetAuthoringContext());
    Data.ReferencesAt = Editor.GetTransactions().GetChangeCount();
    ReadImport(Data, Editor);
    ReadMaterial(Data, Editor);
    const FAssetEditorDesc* const Own = Editor.GetApplication().GetRegistries().GetRegistry<MAssetEditors>().FindDesc(Entry.Type);
    if (Own != nullptr)
    {
        Data.AssetEditor = Own->Create(Editor, Entry.Id);
    }
    if (Entry.Type == FAssetsAssetTypes::Mesh)
    {
        Data.Preview = MakePreview(Entry.Id, Name);
    }
    else if (Entry.Type == FAssetsAssetTypes::Material)
    {
        Data.Preview = MakePreview(GetShownMesh(Data), Name, Entry.Id);
    }
    if (Data.Preview.IsValid())
    {
        RequestShown(Data, Editor);
        Data.View.GetPane().View.SwitchView(EEditorView::Perspective, Data.View.GetPane().PictureSize);
    }
}

void FAssetViewer::ReadImport(FAssetViewerData& Data, MEditor& Editor)
{
    const FAssetEntry* const Entry = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Data.Asset);
    Data.Meta = Entry != nullptr ? FAssetFile::LoadMetaOf(Entry->File) : FAssetMeta();
    Data.bImportChanged = false;
}

TResult<FString> FAssetViewer::SaveImport(FAssetViewerData& Data, MEditor& Editor)
{
    // The .meta file is read again, so only the import settings change
    Data.bImportChanged = false;
    const FString Title = GetTitle(Data, Editor);
    ENGINE_RETURN_IF_ERROR(FAssetMetaEdits::Change(Editor, Data.Asset, FString::Format("Import Settings of {}", Title), [&Data](FAssetMeta& Meta)
    {
        Meta.MeshImport = Data.Meta.MeshImport;
        Meta.TextureImport = Data.Meta.TextureImport;
    }));
    CookClusters(Editor, {Data.Asset});
    return FString::Format("Saved the import settings of {}.", Title);
}

void FAssetViewer::CookClusters(MEditor& Editor, const TArray<FAssetId>& Assets)
{
    // The clusters are part of the cooked data alone, so the mesh draws whole until it is there
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    struct FMeshToCook
    {
        FAssetId Id;
        FString File;
    };
    TArray<FMeshToCook> Meshes;
    for (const FAssetId Id : Assets)
    {
        const FAssetEntry* const Entry = Registry.FindAsset(Id);
        if (Entry != nullptr && Entry->Type == FAssetsAssetTypes::Mesh && FCookedFile::CanCook(Entry->File)
            && FAssetFile::LoadMetaOf(Entry->File).MeshImport.bSelene)
        {
            FMeshToCook& Mesh = Meshes.Emplace();
            Mesh.Id = Id;
            Mesh.File = Entry->File;
        }
    }
    if (Meshes.IsEmpty())
    {
        return;
    }
    MJobSystem& Jobs = Editor.GetApplication().GetSubsystem<MJobSystem>();
    const TSharedPtr<TOptional<TResult<FCook::FReport>>> Report = MakeShared<TOptional<TResult<FCook::FReport>>>();
    const TFunction<FJobHandle(const FString&)> Start = [Report, &Jobs, Folder = FCookedFile::GetDirectory(Registry.GetContentDirectory())](const FString& File)
    {
        Report->Reset();
        return Jobs.Start(1, 1, [Report, &Jobs, File, Folder](int32, int32, int32)
        {
            Report->Emplace(FCook::CookModel(File, Folder, Jobs));
        });
    };
    FEditorTask Task;
    Task.Text = Meshes.Num() == 1 ? FString::Format("Cutting {} into clusters", FPath::GetBaseFileName(Meshes[0].File))
                                  : FString::Format("Cutting {} meshes into clusters", Meshes.Num());
    Task.Total = Meshes.Num() == 1 ? 0 : Meshes.Num();
    Task.Update = [&Editor, Report, Start, Meshes, Job = Start(Meshes[0].File), Index = 0, Errors = TArray<FString>()](FEditorTask& Running) mutable
    {
        if (!MJobSystem::IsDone(Job))
        {
            return true;
        }

        // A mesh that fails does not keep the others from it
        if (Report->GetValue().IsError())
        {
            Errors.Add(Report->GetValue().GetError().Message);
        }
        else
        {
            Editor.GetApplication().GetSubsystem<MRenderAssets>().ReloadMesh(Meshes[Index].Id);
        }
        ++Index;
        Running.Done = Index;
        if (Index < Meshes.Num())
        {
            Job = Start(Meshes[Index].File);
            return true;
        }
        Running.Error = FString::Join(Errors, "\n");
        return false;
    };
    FEditorTasks::Start(Editor, MoveTemp(Task));
}

TOptional<FAssetSizeHintView> FAssetViewer::FindSizeHint(const FAssetViewerData& Data, MEditor& Editor)
{
    const TSharedPtr<const FMeshData> Mesh =
        Data.Type == FAssetsAssetTypes::Mesh ? FindMesh(Data, Editor) : TSharedPtr<const FMeshData>();
    if (!Mesh.IsValid() || Data.Fields.bReadOnly)
    {
        return {};
    }

    return FindSizeHint(Mesh->BoundsMax - Mesh->BoundsMin);
}

TOptional<FAssetSizeHintView> FAssetViewer::FindSizeHint(const FVector& Size)
{
    // A model made in centimeters comes in a hundred times too large, and the other way around
    const float Largest = FMath::Max(Size.X, FMath::Max(Size.Y, Size.Z));
    if (Largest <= 0.0f || (Largest >= SmallestUsual && Largest <= LargestUsual))
    {
        return {};
    }
    const bool bLarge = Largest > LargestUsual;
    FAssetSizeHintView Hint;
    Hint.Text = FString::Format("It is {} {}. Is that right?", FEditorText::FormatLength(Largest), bLarge ? "long" : "small");
    Hint.Fix = bLarge ? "Make 100 Times Smaller" : "Make 100 Times Larger";
    Hint.Factor = bLarge ? 0.01f : 100.0f;
    return Hint;
}

TResult<FString> FAssetViewer::ScaleImport(FAssetViewerData& Data, MEditor& Editor, float Factor)
{
    Data.Meta.MeshImport.Scale *= Factor;
    return SaveImport(Data, Editor);
}

void FAssetViewer::ReadMaterial(FAssetViewerData& Data, MEditor& Editor)
{
    Data.Material.Reset();
    Data.MaterialBase = FMaterial();
    Data.bMaterialChanged = false;
    Data.MaterialReadAt = Editor.GetApplication().GetSubsystem<MRenderAssets>().GetReloads();
    if (Data.Type != FAssetsAssetTypes::Material)
    {
        return;
    }
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const TResult<FString> Text = Registry.LoadText(Data.Asset, FAssetsAssetTypes::Material);
    FMaterial Own;
    if (Text.IsError() || FMaterials::Read(Own, Text.GetValue(), {}).IsError())
    {
        return;
    }
    Data.Material = Own;
    Data.FileBytes = FFileSystem::GetFileSize(Registry.FindAsset(Data.Asset)->File);
    const TResult<FMaterial> Base = Own.BasedOn.IsValid() ? FMaterials::Load(Registry, Own.BasedOn) : TResult<FMaterial>(FMaterial());
    const TResult<FMaterial> Whole = FMaterials::Load(Registry, Data.Asset);
    if (Base.IsOk() && Whole.IsOk())
    {
        Data.Material = Whole.GetValue();
        Data.MaterialBase = Base.GetValue();
        Data.MaterialBase.BasedOn = {};
    }
}

TResult<FString> FAssetViewer::SaveMaterial(FAssetViewerData& Data, MEditor& Editor)
{
    if (!Data.Material.IsSet())
    {
        return MakeError("Only a material has these values.");
    }
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const TResult<FString> Before = Registry.LoadText(Data.Asset, FAssetsAssetTypes::Material);
    const TResult<FMaterial> Saved = FMaterials::Save(Registry, Data.Asset, Data.Material.GetValue(), Data.MaterialBase);
    ReadMaterial(Data, Editor);
    if (Saved.IsError())
    {
        // The picture shows what the file still says
        if (Data.Material.IsSet())
        {
            Editor.GetApplication().GetSubsystem<MRenderAssets>().ShowMaterial(Data.Asset, Data.Material.GetValue());
        }
        return Saved.GetError();
    }
    if (const TResult<FString> After = Registry.LoadText(Data.Asset, FAssetsAssetTypes::Material); Before.IsOk() && After.IsOk())
    {
        FFileEdit Edit;
        Edit.Path = Registry.FindAsset(Data.Asset)->File;
        Edit.Before = *Before;
        Edit.After = *After;
        FFileEdits::Record(Editor.GetTransactions(), FString::Format("Change {}", GetTitle(Data, Editor)), EChangeSource::Editor, {Edit});
    }
    return FString::Format("Saved {}.", GetTitle(Data, Editor));
}

TSharedPtr<MTexture> FAssetViewer::FindPicture(const FAssetViewerData& Data, MEditor& Editor)
{
    return Data.Type == FAssetsAssetTypes::Texture ? FAssetThumbnails::FindPicture(Editor, Data.Asset) : nullptr;
}

void FAssetViewer::ChangeMaterial(FAssetViewerData& Data, MEditor& Editor)
{
    Data.bMaterialChanged = true;
    Editor.GetApplication().GetSubsystem<MRenderAssets>().ShowMaterial(Data.Asset, Data.Material.GetValue());
}

void FAssetViewer::ShowOn(FAssetViewerData& Data, MEditor& Editor, EMaterialShape Shape, FAssetId Mesh)
{
    Data.Shape = Shape;
    Data.ShapeMesh = Mesh;
    RequestShown(Data, Editor);
    TArray<MEntity> Shown;
    Data.Preview->Each<FStaticMeshComponent>([&Shown](MEntity Entity, const FStaticMeshComponent&) { Shown.Add(Entity); });
    for (const MEntity Entity : Shown)
    {
        Entity.EditComponent<FStaticMeshComponent>().Mesh = GetShownMesh(Data);
    }
}

void FAssetViewer::RequestShown(const FAssetViewerData& Data, MEditor& Editor)
{
    const FAssetId Shown = GetShownMesh(Data);
    MAssetLoader& Loader = Editor.GetApplication().GetSubsystem<MAssetLoader>();
    if (Data.Type == FAssetsAssetTypes::Material && Data.Shape != EMaterialShape::Mesh && !Loader.FindMeshData(Shown).IsValid())
    {
        Loader.AddMeshData(Shown, MakeShape(Data.Shape));
    }
    Editor.GetApplication().GetSubsystem<MRenderAssets>().RequestMesh(Shown);
    Loader.RequestMeshData(Shown);
}

FMeshData FAssetViewer::MakeShape(EMaterialShape Shape)
{
    switch (Shape)
    {
    case EMaterialShape::Cube:
        return FMeshes::MakeBox(ShapeRadius * 2.0f);
    case EMaterialShape::Plane:
        return FMeshes::MakePlane(ShapeRadius * 2.0f);
    case EMaterialShape::Cylinder:
        return FMeshes::MakeCylinder(ShapeRadius, ShapeRadius * 2.0f);
    case EMaterialShape::Sphere:
    case EMaterialShape::Mesh:
        break;
    }
    return FMeshes::MakeBall(ShapeRadius);
}

TUniquePtr<MWorld> FAssetViewer::MakePreview(FAssetId Mesh, FStringView Name, FAssetId Material)
{
    TUniquePtr<MWorld> Preview = MWorld::Create();
    const MEntity Entity = Preview->CreateEntity(Name);
    Entity.AddComponent<FTransformComponent>({});
    FStaticMeshComponent Shown;
    Shown.Mesh = Mesh;
    Shown.Material = Material;
    Entity.AddComponent(Shown);
    Preview->RefreshTransforms();
    return Preview;
}

void FAssetViewer::BeginFrame(FAssetViewerData& Data, MEditor& Editor, FVector2 Size, float Density)
{
    Data.View.GetPane().PictureSize = Size * Density;
    Data.View.Density = Density;
    Data.View.GetPane().View.Advance(FViewportNavigation::GetFrameSeconds(Editor));
    const TSharedPtr<const FMeshData> Mesh = FindMesh(Data, Editor);
    const FVector MeshSize = Mesh.IsValid() ? Mesh->BoundsMax - Mesh->BoundsMin : Data.FramedSize;
    if (MeshSize != Data.FramedSize && FrameMesh(Data, Editor, false))
    {
        Data.FramedSize = MeshSize;
    }
    const MDebugDraw* const Debug = Editor.GetDebugDraw();
    Data.Shapes = Mesh.IsValid() ? GetShapes(*Mesh, Debug, Data.bShowSockets, Data.bShowBounds, SUI::GetStyle().Colors.TextMuted)
                                 : TArray<FDebugShape>();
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
    const FAssetId Shown = GetShownMesh(Data);
    return Shown.IsValid() ? Editor.GetApplication().GetSubsystem<MAssetLoader>().FindMeshData(Shown) : nullptr;
}

FAssetId FAssetViewer::GetShownMesh(const FAssetViewerData& Data)
{
    if (Data.Type != FAssetsAssetTypes::Material)
    {
        return Data.Asset;
    }
    return Data.Shape == EMaterialShape::Mesh ? Data.ShapeMesh : GetShapeId(Data.Shape);
}

FAssetId FAssetViewer::GetShapeId(EMaterialShape Shape)
{
    const FName Names[] = {"AssetViewer.Sphere", "AssetViewer.Cube", "AssetViewer.Plane", "AssetViewer.Cylinder"};
    static_assert(GetArrayCount(Names) == GetArrayCount(MaterialShapes) && GetArrayCount(Names) == static_cast<int32>(EMaterialShape::Mesh));
    return FAssetId::FromHash(Names[static_cast<int32>(Shape)].GetTypeHash());
}

TArray<FDebugShape> FAssetViewer::GetShapes(
    const FMeshData& Mesh, const MDebugDraw* Debug, bool bSockets, bool bBounds, FColor BoundsColor)
{
    TArray<FDebugShape> Shapes;
    if (Debug != nullptr && Debug->IsShown(MDebugCategories::Colliders))
    {
        const FDebugCategory* const Category = Debug->FindCategory(MDebugCategories::Colliders);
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
            FDebugShape Point;
            Point.Type = EDebugShape::Point3D;
            Point.From = Place.Location;
            Point.Thickness = SocketPixels;
            Point.bOnTop = true;
            Point.Color = SocketColor;
            Shapes.Add(MoveTemp(Point));
            const FVector Axes[] = {FVector::Forward(), FVector::Right(), FVector::Up()};
            for (int32 Axis = 0; Axis < 3; ++Axis)
            {
                FDebugLines::AddLine(Shapes, FViewportGizmo::GetAxisColor(Axis), Place.Location,
                    Place.Location + Place.Rotation.RotateVector(Axes[Axis]) * Reach);
            }
            FDebugShape Name;
            Name.Type = EDebugShape::Text;
            Name.From = Place.Location + FVector::Up() * (Reach * 0.5f);
            Name.Text = Mesh.Nodes[Index].Name;
            Name.Color = SocketColor;
            Shapes.Add(MoveTemp(Name));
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

FRenderFrame FAssetViewer::MakeFrame(FAssetViewerData& Data, MEditor& Editor, const FRenderViewDesc& Mode, FColor GridColor)
{
    // The preview world has no light of its own, so it gets the fixed sun and sky
    FRenderFrame Frame = FViewportScene::MakeFrame(*Data.Preview, Data.View.GetPane().View, Data.View.GetPane().PictureSize, Mode);

    // Nor does the air of a prefab with a sky belong behind an asset
    if (Frame.Scene.Sky.IsSet())
    {
        FViewportScene::SetDefaultLight(Frame.Scene);
    }
    if (Data.bSceneLight)
    {
        (void)FRenderFrames::AddLights(Editor.GetShownWorld(), Frame.Scene);
    }
    Frame.DebugShapes = Data.Shapes;
    if (Data.bShowGrid && Data.Preview.IsValid())
    {
        Frame.Grid = FViewportDrawing::MakeGrid(Data.View, *Data.Preview, GridColor);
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
        Data.Type == FAssetsAssetTypes::Material ? FMenus::Action("Checker", Toggle, Data.bShowChecker, true, "checker")
                                                 : FMenus::Action("Sockets", Toggle, Data.bShowSockets, true, "sockets"),
    };
    FViewportMenus::AddDebugItems(Items, Editor);
    return Items;
}

TResult<FString> FAssetViewer::RunMenuItem(FAssetViewerData& Data, MEditor& Editor, const FMenuItem& Item)
{
    // The viewer's own things last only while the editor runs
    if (Item.Type == EMenuItemType::Action && Item.Action == static_cast<int32>(EViewportAction::ToggleShow))
    {
        if (Item.Value == "grid")
        {
            Data.bShowGrid = !Data.bShowGrid;
        }
        else if (Item.Value == "bounds")
        {
            Data.bShowBounds = !Data.bShowBounds;
        }
        else if (Item.Value == "sockets")
        {
            Data.bShowSockets = !Data.bShowSockets;
        }
        else if (Item.Value == "checker")
        {
            Data.bShowChecker = !Data.bShowChecker;
        }
        return FString();
    }
    return FViewportMenus::RunMenuItem(Data.View, Editor, Item);
}

TArray<FMenuItem> FAssetViewer::BuildAssetMenu(const FAssetViewerData& Data, MEditor& Editor)
{
    TArray<FMenuItem> Items;
    Items.Add(FMenus::Command(Editor, "content.browse", MCommandArguments().SetArgument("asset", Data.Asset.ToString())));
    Items.Add(FMenus::Separator());
    Items.Add(FMenus::Action("Copy Path", EAssetViewerAction::CopyPath, false, true, {}, "Puts its path in Content on the clipboard"));
    Items.Add(FMenus::Action("Show in File Manager", EAssetViewerAction::ShowInFileManager));
    Items.Add(FMenus::Action("Open in Default App", EAssetViewerAction::OpenInApp));
    return Items;
}

TResult<FString> FAssetViewer::RunAssetMenuItem(const FAssetViewerData& Data, MEditor& Editor, const FMenuItem& Item)
{
    if (Item.Type != EMenuItemType::Action)
    {
        return FMenus::Run(Editor, Item);
    }
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const FAssetEntry* const Entry = Registry.FindAsset(Data.Asset);
    if (Entry == nullptr)
    {
        return FString();
    }
    switch (static_cast<EAssetViewerAction>(Item.Action))
    {
    case EAssetViewerAction::CopyPath:
        SUI::CopyToClipboard(Registry.GetDisplayPath(*Entry));
        return FString("Copied the path.");
    case EAssetViewerAction::ShowInFileManager:
        ENGINE_RETURN_IF_ERROR(FPlatformShell::OpenFile(FPath::GetDirectory(Entry->File)));
        break;
    case EAssetViewerAction::OpenInApp:
        // The other program could save over it
        ENGINE_RETURN_IF_ERROR(MAssetRegistry::CheckCanChange(*Entry));
        ENGINE_RETURN_IF_ERROR(FPlatformShell::OpenFile(Entry->File));
        break;
    }
    return FString();
}

FString FAssetViewer::GetTitle(const FAssetViewerData& Data, MEditor& Editor)
{
    const FAssetEntry* const Entry = Data.Asset.IsValid() ? Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Data.Asset) : nullptr;
    return Entry != nullptr ? MAssetRegistry::GetDisplayName(*Entry) : FString();
}

void FAssetViewer::Refresh(FAssetViewerData& Data, MEditor& Editor)
{
    if (!Data.Asset.IsValid())
    {
        return;
    }

    // An asset that went away has its tab closed by the tool
    const FAssetEntry* const Entry = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Data.Asset);
    if (Entry == nullptr)
    {
        Data.Asset = FAssetId();
        Data.bMaterialChanged = false;
        Data.bImportChanged = false;
        Data.AssetEditor.Reset();
        return;
    }

    // Its file may have changed outside the viewer or through undo; a change made here comes first
    MRenderAssets& Assets = Editor.GetApplication().GetSubsystem<MRenderAssets>();
    const uint64 Changes = Editor.GetTransactions().GetChangeCount();
    const bool bChanges = Data.ReferencesAt != Changes;
    if (!Data.bMaterialChanged && (bChanges || Data.MaterialReadAt != Assets.GetReloads()))
    {
        ReadMaterial(Data, Editor);
        if (bChanges && Data.Material.IsSet())
        {
            Assets.ShowMaterial(Data.Asset, Data.Material.GetValue());
        }
    }
    const bool bFile = Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetChangedAssets().Contains(Data.Asset);
    if (!Data.bImportChanged && (bChanges || bFile))
    {
        // Undo writes the file too, and what it says shows at once
        const FAssetMeta Before = Data.Meta;
        ReadImport(Data, Editor);
        if (!Before.HasSameImport(Data.Meta))
        {
            Editor.GetApplication().GetSubsystem<MAssetRegistry>().PollSoon();
        }
    }
    if (Data.AssetEditor.IsValid() && !Data.AssetEditor->HasChange() && (bChanges || bFile))
    {
        Data.AssetEditor->Read();
    }
    if (!bChanges)
    {
        return;
    }
    Data.ReferencesAt = Changes;
    Data.FileBytes = FFileSystem::GetFileSize(Entry->File);
    Data.Users = FAssetCommands::FindUsers(Data.Asset, Editor.GetAuthoringContext());
}

TArray<FAssetFactSectionView> FAssetViewer::GetFacts(const FAssetViewerData& Data, MEditor& Editor)
{
    const FAssetEntry* const Entry = Data.Asset.IsValid() ? Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Data.Asset) : nullptr;
    if (Entry == nullptr)
    {
        return {};
    }
    const FString FileSize = Data.FileBytes.IsSet() ? FEditorText::FormatBytes(Data.FileBytes.GetValue()) : FString();

    // What it is and where it lives, then what its type holds
    TArray<FAssetFactSectionView> Sections;
    const FString Folder = FPath::GetDirectory(Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetDisplayPath(*Entry));
    const FString TypeLabel = Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetLabel(Data.Type);
    FAssetFactSectionView Identity = FAssetFactSectionView("Asset");
    AddFact(Identity, "Type", TypeLabel);
    AddFact(Identity, "Folder", Folder);
    Sections.Add(MoveTemp(Identity));
    if (Data.Type == FAssetsAssetTypes::Mesh)
    {
        if (const TSharedPtr<const FMeshData> Mesh = FindMesh(Data, Editor); Mesh.IsValid())
        {
            AddMeshFacts(Sections, *Mesh, Data);
        }
        else
        {
            FAssetFactSectionView Geometry = FAssetFactSectionView("Geometry");
            AddFact(Geometry, "Triangles", "reading\xE2\x80\xA6");
            Sections.Add(MoveTemp(Geometry));
        }
    }
    else if (Data.Type == FAssetsAssetTypes::Texture)
    {
        FAssetFactSectionView Image = FAssetFactSectionView("Image");
        if (const TSharedPtr<MTexture> Picture = FindPicture(Data, Editor); Picture.IsValid())
        {
            const FVector2 Size = Picture->GetSize();
            AddFact(Image, "Size", FString::Format("{} \xC3\x97 {}", static_cast<int32>(Size.X), static_cast<int32>(Size.Y)));
        }
        if (!FileSize.IsEmpty())
        {
            AddFact(Image, "File Size", FileSize);
        }
        Sections.Add(MoveTemp(Image));
    }
    else if (!FileSize.IsEmpty())
    {
        FAssetFactSectionView File = FAssetFactSectionView(TypeLabel);
        if (Data.Type == FAudioAssetTypes::Sound)
        {
            AddSoundFacts(File, Data, Editor);
        }
        AddFact(File, "File Size", FileSize);
        Sections.Add(MoveTemp(File));
    }
    Sections.Add(MakeUsers(Data, Editor));

    // Only sections with rows, and with a search only what matches it
    TArray<FAssetFactSectionView> Shown;
    for (FAssetFactSectionView& Section : Sections)
    {
        if (!Data.Fields.Search.IsEmpty() && !Section.Name.Contains(Data.Fields.Search, ECaseSensitivity::Insensitive))
        {
            TArray<FAssetFactView> Kept;
            for (const FAssetFactView& Fact : Section.Facts)
            {
                if (Fact.Label.Contains(Data.Fields.Search, ECaseSensitivity::Insensitive) || Fact.Value.Contains(Data.Fields.Search, ECaseSensitivity::Insensitive))
                {
                    Kept.Add(Fact);
                }
            }
            Section.Facts = MoveTemp(Kept);
        }
        if (!Section.Facts.IsEmpty())
        {
            Section.bFolded = SAssetFields::IsFolded(Data.Fields, Section.Name);
            Shown.Add(MoveTemp(Section));
        }
    }
    return Shown;
}

FColor FAssetViewer::GetBackground()
{
    return BackgroundColor;
}

void FAssetViewer::AddFact(FAssetFactSectionView& Section, FString Label, FString Value, FString Tooltip)
{
    FAssetFactView Fact;
    Fact.Label = MoveTemp(Label);
    Fact.Value = MoveTemp(Value);
    Fact.Tooltip = MoveTemp(Tooltip);
    Section.Facts.Add(MoveTemp(Fact));
}

void FAssetViewer::AddWarning(FAssetFactSectionView& Section, FString Text)
{
    FAssetFactView Warning;
    Warning.Value = MoveTemp(Text);
    Section.Facts.Add(MoveTemp(Warning));
}

void FAssetViewer::AddSoundFacts(FAssetFactSectionView& Section, const FAssetViewerData& Data, MEditor& Editor)
{
    if (const TSharedPtr<MSound> Sound = FAssetThumbnails::FindSound(Editor, Data.Asset); Sound.IsValid())
    {
        AddFact(Section, "Length", FString::Format("{:.2f} s", Sound->GetDuration()));
        AddFact(Section, "Channels", Sound->GetChannels() == 1 ? "Mono" : (Sound->GetChannels() == 2 ? "Stereo" : FString::Format("{}", Sound->GetChannels())));
        AddFact(Section, "Sample Rate", FString::Format("{} Hz", FString::GroupDigits(Sound->GetSampleRate())));
    }
}

void FAssetViewer::AddMeshFacts(TArray<FAssetFactSectionView>& Sections, const FMeshData& Mesh, const FAssetViewerData& Data)
{
    // Geometry: the full mesh's counts and size
    const TArray<int32> LodTriangles = FEditorText::CountLodTriangles(Mesh);
    int32 Draws = 0;
    for (const FMeshSection& Section : Mesh.Sections)
    {
        Draws += Section.Lod == 0 ? 1 : 0;
    }
    const FVector Size = Mesh.BoundsMax - Mesh.BoundsMin;
    FAssetFactSectionView Geometry = FAssetFactSectionView("Geometry");
    AddFact(Geometry, "Triangles", FString::GroupDigits(LodTriangles[0]));
    AddFact(Geometry, "Draws", FString::GroupDigits(Draws));
    AddFact(Geometry, "Images", FString::GroupDigits(FEditorText::CountImages(Mesh)));
    AddFact(Geometry, "Nodes", FString::GroupDigits(Mesh.Nodes.Num()));
    AddFact(Geometry, "Size", FEditorText::FormatSize(Size), "Length, width and height");
    if (Data.FileBytes.IsSet())
    {
        AddFact(Geometry, "File Size", FEditorText::FormatBytes(Data.FileBytes.GetValue()));
    }
    Sections.Add(MoveTemp(Geometry));

    // Each level of detail past the full mesh
    if (LodTriangles.Num() > 1)
    {
        FAssetFactSectionView Lods = FAssetFactSectionView("LODs");
        for (int32 Level = 0; Level < LodTriangles.Num(); ++Level)
        {
            AddFact(Lods, FString::Format("LOD {}", Level), FString::FormatCount(LodTriangles[Level], "triangle", "triangles"));
        }
        Sections.Add(MoveTemp(Lods));
    }

    // Each material by slot: its images, and metal and roughness in the tooltip
    FAssetFactSectionView Materials = FAssetFactSectionView("Materials");
    FString RunValue;
    int32 RunStart = 0;
    for (int32 Slot = 0; Slot < Mesh.Materials.Num(); ++Slot)
    {
        const FMeshMaterial& Material = Mesh.Materials[Slot];
        const int32 Images[] = {Material.BaseColorImage, Material.MetalRoughImage, Material.NormalImage, Material.OcclusionImage,
            Material.EmissiveImage};
        int32 Count = 0;
        for (const int32 Image : Images)
        {
            Count += Image >= 0 ? 1 : 0;
        }
        const FString Value = Count > 0 ? FString::FormatCount(Count, "image", "images") : FString("Color only");
        if (Slot > 0 && Value == RunValue)
        {
            FAssetFactView& Run = Materials.Facts.Last();
            Run.Label = FString::Format("Slots {} to {}", RunStart, Slot);
            Run.Value = FString::Format("{} each", Value);
            Run.Tooltip = FString::Format("{} slots", Slot - RunStart + 1);
            continue;
        }
        RunValue = Value;
        RunStart = Slot;
        AddFact(Materials, FString::Format("Slot {}", Slot), Value,
            FString::Format("Metallic {:.2f}, roughness {:.2f}", Material.Metallic, Material.Roughness));
    }
    Sections.Add(MoveTemp(Materials));

    // The shapes the art gives for collision, counted by type
    if (!Mesh.Collision.IsEmpty())
    {
        int32 Counts[ShapeTypes] = {};
        for (const FMeshCollision& Shape : Mesh.Collision)
        {
            ++Counts[static_cast<int32>(Shape.Shape)];
        }
        TArray<FString> Parts;
        for (int32 Type = 0; Type < ShapeTypes; ++Type)
        {
            if (Counts[Type] > 0)
            {
                Parts.Add(FString::FormatCount(Counts[Type], ShapeNames[Type], ShapePluralNames[Type]));
            }
        }
        FAssetFactSectionView Collision = FAssetFactSectionView("Collision");
        AddFact(Collision, "Shapes", FString::Join(Parts, ", "));
        Sections.Add(MoveTemp(Collision));
    }

    // What reading the file left out, a row each
    FAssetFactSectionView Warnings = FAssetFactSectionView("Warnings");
    for (const FString& Warning : Mesh.Warnings)
    {
        AddWarning(Warnings, Warning);
    }
    Sections.Add(MoveTemp(Warnings));
}

FAssetFactSectionView FAssetViewer::MakeUsers(const FAssetViewerData& Data, MEditor& Editor)
{
    // Each asset once, in the order found, counting how often it points at the shown one
    const MAssetRegistry& Assets = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    FAssetFactSectionView Users = FAssetFactSectionView("Used By");
    TArray<int32> Counts;
    for (const FAssetReference& Reference : Data.Users.References)
    {
        const FAssetEntry* const Holder = Reference.Holder.IsValid() ? Assets.FindAsset(Reference.Holder) : nullptr;
        if (Holder == nullptr)
        {
            continue;
        }
        const int32 Index = Users.Facts.IndexOfByPredicate([&Reference](const FAssetFactView& Fact)
        {
            return Fact.User == Reference.Holder;
        });
        if (Index >= 0)
        {
            ++Counts[Index];
            continue;
        }
        FAssetFactView User;
        User.Value = MAssetRegistry::GetDisplayName(*Holder);
        User.User = Holder->Id;
        User.UserType = Holder->Type;
        Users.Facts.Add(MoveTemp(User));
        Counts.Add(1);
    }
    for (int32 Index = 0; Index < Users.Facts.Num(); ++Index)
    {
        FAssetFactView& User = Users.Facts[Index];
        const FString Uses = FScene::HoldsObjects(User.UserType) ? FString::FormatCount(Counts[Index], "entity", "entities")
                                                                 : FString::FormatCount(Counts[Index], "field", "fields");
        User.Tooltip = FString::Format("Open {} ({}){}{}", User.Value, Assets.GetLabel(User.UserType), FEditorText::Separator, Uses);
    }
    for (const FUnreadAsset& Unread : Data.Users.Unread)
    {
        AddWarning(Users, FString::Format("{} cannot be read and may use it too: {}", Unread.Where, Unread.Reason));
    }
    return Users;
}
