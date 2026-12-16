#include "AssetViewerPanel/Library/FAssetViewer.h"

#include "Application/MApplication.h"
#include "Assets/FAssetsAssetTypes.h"
#include "Assets/Library/FAssetMetaFile.h"
#include "Assets/MAssetLoader.h"
#include "Assets/MAssetRegistry.h"
#include "Audio/FAudioAssetTypes.h"
#include "Audio/MAudio.h"
#include "Commands/Library/FAssetCommands.h"
#include "Commands/MCommands.h"
#include "Common/Library/FEditorText.h"
#include "Components/Data/Components.h"
#include "Debug/Library/FDebugLines.h"
#include "Debug/MDebugCategories.h"
#include "Debug/MDebugDraw.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "MEditor.h"
#include "Materials/Library/FMaterials.h"
#include "Meshes/Library/FMeshes.h"
#include "Panels/FEditorPanels.h"
#include "Panels/MEditorTool.h"
#include "Physics3D/Library/FPhysics3DDebug.h"
#include "Platform/Library/FPlatformShell.h"
#include "Rendering/MRenderAssets.h"
#include "Rendering/MTexture.h"
#include "SceneEditing/MSceneDocument.h"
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

// The side of a socket's point, in pixels, and how far its axes reach, as a share of the mesh's largest side
static constexpr float SocketPixels = 7.0f;
static constexpr float SocketAxisShare = 0.08f;

// The radius of the ball that a material is shown on, in centimeters: large enough for the lines of a 1 m grid on it
static constexpr float BallRadius = 100.0f;

// The color of the sockets' points and names
static constexpr FColor SocketColor = FColor::FromHex(0xE58BD8);

// Each collision shape's name, alone and many, in the order of its types
static constexpr FStringView ShapeNames[] = {"box", "sphere", "capsule", "hull"};
static constexpr FStringView ShapePluralNames[] = {"boxes", "spheres", "capsules", "hulls"};
static constexpr int32 ShapeTypes = GetArrayCount(ShapeNames);
static_assert(GetArrayCount(ShapePluralNames) == ShapeTypes && static_cast<int32>(EMeshCollisionShape::Hull) == ShapeTypes - 1);

// The preview's background, near black as the scene view's
static constexpr FColor BackgroundColor = FColor::FromHex(0x0B0D11);

void FAssetViewer::Start(MEditorTool& Tool, FAssetViewerData& Data, MEditor& Editor)
{
    Tool.RegisterCommand({
        .Id = "asset.view",
        .Title = "View Asset",
        .Category = "Asset",
        .Description = "Opens an asset other than a scene or prefab in the Asset Viewer: a mesh in a world of its own, "
                       "a texture's picture, a sound with Play, and what any asset holds and what uses it.",
        .Inputs = {{.Name = "asset",
            .Type = "asset",
            .bRequired = true,
            .Description = "The asset's name, its path in Content such as Meshes/Rover, or its id"}},
        .Run = [&Data, &Editor](const MCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        const FString* const Asset = Arguments.FindArgument("asset");
        return Open(Data, Editor, Asset != nullptr ? FStringView(*Asset) : FStringView());
    },
    });
    Tool.RegisterCommand({
        .Id = "asset.play",
        .Title = "Play Sound",
        .Category = "Asset",
        .Description = "Plays the sound open in the Asset Viewer once, as its Play button does.",
        .Run = [&Data, &Editor](const MCommandArguments&) -> TResult<FCommandResult>
    {
        if (Data.Type != FAudioAssetTypes::Sound || !Data.Asset.IsValid())
        {
            return MakeError("The Asset Viewer has no sound open: open one first, such as asset.view Sounds/Hit.wav.");
        }
        const FRunResult Played = PlaySound(Data, Editor);
        if (Played.Type == EUINotify::Warning)
        {
            return MakeError("{}", Played.Message);
        }
        return FCommandResult{.Message = FString::Format("Playing {}.", GetTitle(Data, Editor))};
    },
    });
}

void FAssetViewer::Stop(FAssetViewerData& Data, MEditor& Editor)
{
    Editor.GetApplication().GetSubsystem<MAudio>().Stop(Data.Hearing);
    Data.Preview.Reset();
}

TResult<FCommandResult> FAssetViewer::Open(FAssetViewerData& Data, MEditor& Editor, FStringView Asset)
{
    // Scenes and prefabs open where they are edited, so a name shared with one finds the other type
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    TArray<FName> Viewable;
    for (const FAssetTypeDesc* const Type : Registry.GetAssetTypes().GetSorted())
    {
        if (!Type->bFolderAsset)
        {
            Viewable.Add(Type->Name);
        }
    }
    const TResult<FAssetEntry> Found = Registry.Resolve(Asset, Viewable);
    ENGINE_RETURN_IF_ERROR(Found);
    const FAssetEntry& Entry = Found.GetValue();
    const FString Name = MAssetRegistry::GetDisplayName(Entry);

    // A change of the material shown until now is kept
    if (Data.bMaterialChanged)
    {
        (void)SaveMaterial(Data, Editor);
    }

    // The asset with its file's size and what points at it; a mesh in a world of its own, read for its collision,
    // sockets and facts, and a material on a ball in one
    Editor.GetApplication().GetSubsystem<MAudio>().Stop(Data.Hearing);
    Data.Asset = Entry.Id;
    Data.Type = Entry.Type;
    Data.FileBytes = FFileSystem::GetFileSize(Entry.SourcePath);
    Data.References = FAssetCommands::FindReferences(Entry.Id, Editor.GetAssetContext());
    Data.ReferencesAt = Editor.GetTransactions().GetChangeCount();
    Data.Search = FString();
    Data.Preview.Reset();
    Data.Import = FMeshImportSettings();
    ReadMaterial(Data, Editor);
    MAssetLoader& Loader = Editor.GetApplication().GetSubsystem<MAssetLoader>();
    if (Entry.Type == FAssetsAssetTypes::Mesh)
    {
        const TResult<FAssetMeta> Meta = FAssetMetaFile::Load(FAssetMetaFile::GetMetaPath(Entry.SourcePath));
        Data.Import = Meta.IsOk() ? Meta->Import : FMeshImportSettings();
        Data.Preview = MakePreview(Entry.Id, Name);
    }
    else if (Entry.Type == FAssetsAssetTypes::Material)
    {
        if (!Loader.FindMeshData(GetBall()).IsValid())
        {
            Loader.AddMeshData(GetBall(), FMeshes::MakeBall(BallRadius));
        }
        Data.Preview = MakePreview(GetBall(), Name, Entry.Id);
    }
    if (Data.Preview.IsValid())
    {
        Editor.GetApplication().GetSubsystem<MRenderAssets>().RequestMesh(GetShownMesh(Data));
        Loader.RequestMeshData(GetShownMesh(Data));
        Data.bFramed = false;
        Data.View.GetPane().View.SwitchView(EEditorView::Perspective, Data.View.GetPane().PictureSize);
    }
    Editor.GetApplication().GetUI().FocusPanel(FEditorPanels::AssetViewer);
    return FCommandResult{.Message = FString::Format("Opened {}.", Name)};
}

FRunResult FAssetViewer::PlaySound(FAssetViewerData& Data, MEditor& Editor)
{
    MAudio& Audio = Editor.GetApplication().GetSubsystem<MAudio>();
    Audio.Stop(Data.Hearing);
    const TSharedPtr<MSound> Sound = FAssetThumbnails::FindSound(Editor, Data.Asset);
    if (!Sound.IsValid())
    {
        return {.Message = FString::Format("{} cannot be read.", GetTitle(Data, Editor)), .Type = EUINotify::Warning};
    }
    Data.Hearing = Audio.Play(Sound);
    return {};
}

bool FAssetViewer::CanChange(const FAssetViewerData& Data, MEditor& Editor)
{
    const FAssetEntry* const Entry = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Data.Asset);
    return Entry != nullptr && MAssetRegistry::CheckCanChange(*Entry).IsOk();
}

FRunResult FAssetViewer::SaveImport(const FAssetViewerData& Data, MEditor& Editor)
{
    // The .meta file is read again, so only the import settings change
    const FAssetEntry* const Entry = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Data.Asset);
    if (Entry == nullptr || Entry->Type != FAssetsAssetTypes::Mesh)
    {
        return {.Message = "Only a mesh has import settings.", .Type = EUINotify::Warning};
    }
    if (const TResult<void> CanChange = MAssetRegistry::CheckCanChange(*Entry); CanChange.IsError())
    {
        return {.Message = CanChange.GetError().Message, .Type = EUINotify::Warning};
    }
    const FString MetaPath = FAssetMetaFile::GetMetaPath(Entry->SourcePath);
    TResult<FAssetMeta> Meta = FAssetMetaFile::Load(MetaPath);
    if (Meta.IsError())
    {
        return {.Message = Meta.GetError().Message, .Type = EUINotify::Warning};
    }
    Meta->Import = Data.Import;
    if (const TResult<void> Saved = FAssetMetaFile::Save(*Meta, MetaPath); Saved.IsError())
    {
        return {.Message = Saved.GetError().Message, .Type = EUINotify::Warning};
    }
    return {.Message = FString::Format("Saved the import settings of {}.", GetTitle(Data, Editor))};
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
    Data.FileBytes = FFileSystem::GetFileSize(Registry.FindAsset(Data.Asset)->SourcePath);
    const TResult<FMaterial> Base = Own.BasedOn.IsValid() ? FMaterials::Load(Registry, Own.BasedOn) : TResult<FMaterial>(FMaterial());
    const TResult<FMaterial> Whole = FMaterials::Load(Registry, Data.Asset);
    if (Base.IsOk() && Whole.IsOk())
    {
        Data.Material = Whole.GetValue();
        Data.MaterialBase = Base.GetValue();
        Data.MaterialBase.BasedOn = {};
    }
}

FRunResult FAssetViewer::SaveMaterial(FAssetViewerData& Data, MEditor& Editor)
{
    if (!Data.Material.IsSet())
    {
        return {.Message = "Only a material has these values.", .Type = EUINotify::Warning};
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
        return {.Message = Saved.GetError().Message, .Type = EUINotify::Warning};
    }
    if (const TResult<FString> After = Registry.LoadText(Data.Asset, FAssetsAssetTypes::Material); Before.IsOk() && After.IsOk())
    {
        FFileEdits::Record(Editor.GetTransactions(), FString::Format("Change {}", GetTitle(Data, Editor)), EChangeSource::Editor,
            {{.Path = Registry.FindAsset(Data.Asset)->SourcePath, .Before = *Before, .After = *After}});
    }
    return {.Message = FString::Format("Saved {}.", GetTitle(Data, Editor))};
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

TUniquePtr<MWorld> FAssetViewer::MakePreview(FAssetId Mesh, FStringView Name, FAssetId Material)
{
    TUniquePtr<MWorld> Preview = MWorld::Create();
    const MEntity Entity = Preview->CreateEntity(Name);
    Entity.AddComponent<FTransformComponent>({});
    Entity.AddComponent<FStaticMeshComponent>({.Mesh = Mesh, .Material = Material});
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
    return Data.Type == FAssetsAssetTypes::Material ? GetBall() : Data.Asset;
}

FAssetId FAssetViewer::GetBall()
{
    return FAssetId::FromHash(FName("AssetViewer.Ball").GetTypeHash());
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
            Shapes.Add({.Type = EDebugShape::Point3D,
                .From = Place.Location,
                .Thickness = SocketPixels,
                .bOnTop = true,
                .Color = SocketColor});
            const FVector Axes[] = {FVector::Forward(), FVector::Right(), FVector::Up()};
            for (int32 Axis = 0; Axis < 3; ++Axis)
            {
                Shapes.Add({.Type = EDebugShape::Line3D,
                    .From = Place.Location,
                    .To = Place.Location + Place.Rotation.RotateVector(Axes[Axis]) * Reach,
                    .Color = FViewportGizmo::GetAxisColor(Axis)});
            }
            Shapes.Add({.Type = EDebugShape::Text,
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

FRenderFrame FAssetViewer::MakeFrame(FAssetViewerData& Data, const FRenderViewDesc& Mode, FColor GridColor)
{
    // The preview world has no light of its own, so it gets the fixed sun and sky and automatic exposure
    FRenderFrame Frame = FViewportScene::MakeFrame(*Data.Preview, Data.View.GetPane().View, Data.View.GetPane().PictureSize, Mode);

    // Nor does the air of a prefab with a sky belong behind an asset
    if (Frame.Scene.Sky.IsSet())
    {
        FViewportScene::SetDefaultLight(Frame.Scene);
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
        FMenus::Action("Sockets", Toggle, Data.bShowSockets, true, "sockets"),
    };
    FViewportMenus::AddDebugItems(Items, Editor);
    return Items;
}

FRunResult FAssetViewer::RunMenuItem(FAssetViewerData& Data, MEditor& Editor, const FMenuItem& Item)
{
    // The viewer's own things last only while the editor runs
    if (Item.Type == EMenuItemType::Action && Item.Action == static_cast<int32>(EViewportAction::ToggleShow))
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

FRunResult FAssetViewer::RunAssetMenuItem(const FAssetViewerData& Data, MEditor& Editor, const FMenuItem& Item)
{
    if (Item.Type != EMenuItemType::Action)
    {
        return FMenus::Run(Editor, Item);
    }
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const FAssetEntry* const Entry = Registry.FindAsset(Data.Asset);
    if (Entry == nullptr)
    {
        return {};
    }
    TResult<void> Opened;
    switch (static_cast<EAssetViewerAction>(Item.Action))
    {
    case EAssetViewerAction::CopyPath:
        SUI::CopyToClipboard(Registry.GetDisplayPath(*Entry));
        return {.Message = FString("Copied the path."), .Type = EUINotify::Success};
    case EAssetViewerAction::ShowInFileManager:
        Opened = FPlatformShell::OpenFile(FPath::GetDirectory(Entry->SourcePath));
        break;
    case EAssetViewerAction::OpenInApp:
        // The other program could save over it
        Opened = MAssetRegistry::CheckCanChange(*Entry);
        if (Opened.IsOk())
        {
            Opened = FPlatformShell::OpenFile(Entry->SourcePath);
        }
        break;
    }
    return Opened.IsError() ? FRunResult{.Message = Opened.GetError().Message, .Type = EUINotify::Warning} : FRunResult{};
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

    // An asset that went away leaves the viewer empty, its sound silent
    const FAssetEntry* const Entry = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Data.Asset);
    if (Entry == nullptr)
    {
        Editor.GetApplication().GetSubsystem<MAudio>().Stop(Data.Hearing);
        Data.Asset = FAssetId();
        Data.Preview.Reset();
        Data.References.Clear();
        Data.FileBytes.Reset();
        Data.Material.Reset();
        Data.bMaterialChanged = false;
        return;
    }

    // Its file may have changed outside the viewer, or through undo, which shows at once; a change being made here
    // comes first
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
    if (!bChanges)
    {
        return;
    }
    Data.ReferencesAt = Changes;
    Data.FileBytes = FFileSystem::GetFileSize(Entry->SourcePath);
    Data.References = FAssetCommands::FindReferences(Data.Asset, Editor.GetAssetContext());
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
    Sections.Add({.Name = "Asset",
        .Facts = {{.Label = "Type", .Value = Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetLabel(Data.Type)},
            {.Label = "Folder", .Value = Folder}}});
    if (Data.Type == FAssetsAssetTypes::Mesh)
    {
        if (const TSharedPtr<const FMeshData> Mesh = FindMesh(Data, Editor); Mesh.IsValid())
        {
            AddMeshFacts(Sections, *Mesh, Data);
        }
        else
        {
            Sections.Add({.Name = "Geometry", .Facts = {{.Label = "Triangles", .Value = "reading\xE2\x80\xA6"}}});
        }
    }
    else if (Data.Type == FAssetsAssetTypes::Texture)
    {
        FAssetFactSectionView Image{.Name = "Image"};
        if (const TSharedPtr<MTexture> Picture = FindPicture(Data, Editor); Picture.IsValid())
        {
            const FVector2 Size = Picture->GetSize();
            Image.Facts.Add({.Label = "Size", .Value = FString::Format("{} \xC3\x97 {}", static_cast<int32>(Size.X), static_cast<int32>(Size.Y))});
        }
        if (!FileSize.IsEmpty())
        {
            Image.Facts.Add({.Label = "File Size", .Value = FileSize});
        }
        Sections.Add(Image);
    }
    else if (!FileSize.IsEmpty())
    {
        Sections.Add({.Name = Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetLabel(Data.Type), .Facts = {{.Label = "File Size", .Value = FileSize}}});
    }
    Sections.Add(MakeUsers(Data, Editor));

    // Only sections with rows, and with a search only what matches it
    TArray<FAssetFactSectionView> Shown;
    for (FAssetFactSectionView& Section : Sections)
    {
        if (!Data.Search.IsEmpty() && !Section.Name.Contains(Data.Search, ECaseSensitivity::Insensitive))
        {
            TArray<FAssetFactView> Kept;
            for (const FAssetFactView& Fact : Section.Facts)
            {
                if (Fact.Label.Contains(Data.Search, ECaseSensitivity::Insensitive) || Fact.Value.Contains(Data.Search, ECaseSensitivity::Insensitive))
                {
                    Kept.Add(Fact);
                }
            }
            Section.Facts = MoveTemp(Kept);
        }
        if (!Section.Facts.IsEmpty())
        {
            Section.bFolded = Data.Search.IsEmpty() && Data.Folded.Contains(Section.Name);
            Shown.Add(MoveTemp(Section));
        }
    }
    return Shown;
}

void FAssetViewer::ToggleFolded(FAssetViewerData& Data, FStringView Name)
{
    if (Data.Folded.Contains(FString(Name)))
    {
        Data.Folded.Remove(FString(Name));
    }
    else
    {
        Data.Folded.Add(FString(Name));
    }
}

FColor FAssetViewer::GetBackground()
{
    return BackgroundColor;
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
    FAssetFactSectionView Geometry{.Name = "Geometry"};
    Geometry.Facts.Add({.Label = "Triangles", .Value = FString::GroupDigits(LodTriangles[0])});
    Geometry.Facts.Add({.Label = "Draws", .Value = FString::GroupDigits(Draws)});
    Geometry.Facts.Add({.Label = "Images", .Value = FString::GroupDigits(FEditorText::CountImages(Mesh))});
    Geometry.Facts.Add({.Label = "Nodes", .Value = FString::GroupDigits(Mesh.Nodes.Num())});
    Geometry.Facts.Add({.Label = "Bounds",
        .Value = FString::Format("{} \xC3\x97 {} \xC3\x97 {} cm", FString::GroupDigits(FMath::RoundToInt(Size.X)),
            FString::GroupDigits(FMath::RoundToInt(Size.Y)), FString::GroupDigits(FMath::RoundToInt(Size.Z)))});
    if (Data.FileBytes.IsSet())
    {
        Geometry.Facts.Add({.Label = "File Size", .Value = FEditorText::FormatBytes(Data.FileBytes.GetValue())});
    }
    Sections.Add(Geometry);

    // Each level of detail past the full mesh
    if (LodTriangles.Num() > 1)
    {
        FAssetFactSectionView Lods{.Name = "LODs"};
        for (int32 Level = 0; Level < LodTriangles.Num(); ++Level)
        {
            Lods.Facts.Add({.Label = FString::Format("LOD {}", Level), .Value = FString::FormatCount(LodTriangles[Level], "triangle", "triangles")});
        }
        Sections.Add(Lods);
    }

    // Each material by its slot: the images it shows, and its metal and roughness in the tooltip; neighboring slots that
    // show as many images share one row
    FAssetFactSectionView Materials{.Name = "Materials"};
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
        Materials.Facts.Add({.Label = FString::Format("Slot {}", Slot),
            .Value = Value,
            .Tooltip = FString::Format("Metallic {:.2f}, roughness {:.2f}", Material.Metallic, Material.Roughness)});
    }
    Sections.Add(Materials);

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
        Sections.Add({.Name = "Collision", .Facts = {{.Label = "Shapes", .Value = FString::Join(Parts, ", ")}}});
    }

    // What reading the file left out, a row each
    FAssetFactSectionView Warnings{.Name = "Warnings"};
    for (const FString& Warning : Mesh.Warnings)
    {
        Warnings.Facts.Add({.Value = Warning});
    }
    Sections.Add(Warnings);
}

FAssetFactSectionView FAssetViewer::MakeUsers(const FAssetViewerData& Data, MEditor& Editor)
{
    // Each asset once, in the order found, counting how often it points at the shown one
    const MAssetRegistry& Assets = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    FAssetFactSectionView Users{.Name = "Used By"};
    TArray<int32> Counts;
    for (const FAssetReference& Reference : Data.References)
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
        Users.Facts.Add({.Value = MAssetRegistry::GetDisplayName(*Holder), .User = Holder->Id, .UserType = Holder->Type});
        Counts.Add(1);
    }
    for (int32 Index = 0; Index < Users.Facts.Num(); ++Index)
    {
        FAssetFactView& User = Users.Facts[Index];
        const FString Uses = Assets.IsFolderAsset(User.UserType) ? FString::FormatCount(Counts[Index], "entity", "entities")
                                                                 : FString::FormatCount(Counts[Index], "field", "fields");
        User.Tooltip = FString::Format("Open {} ({}){}{}", User.Value, Assets.GetLabel(User.UserType), FEditorText::Separator, Uses);
    }
    return Users;
}
