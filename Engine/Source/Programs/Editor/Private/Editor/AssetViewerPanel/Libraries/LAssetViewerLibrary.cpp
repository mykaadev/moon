#include "Editor/AssetViewerPanel/Libraries/LAssetViewerLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Materials/Libraries/LMaterialsLibrary.h"
#include "Assets/Meshes/Libraries/LMeshesLibrary.h"
#include "Assets/Objects/MAssetLoader.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Audio/Assets/ASoundAsset.h"
#include "Audio/Types/FAudioAssetTypes.h"
#include "Authoring/Commands/Libraries/LAssetCommandsLibrary.h"
#include "Authoring/SceneEditing/Objects/MSceneDocument.h"
#include "Authoring/Transactions/Libraries/LFileEditsLibrary.h"
#include "Authoring/Transactions/Objects/MTransactions.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Editor/AssetViewerPanel/Libraries/LMaterialGraphViewLibrary.h"
#include "Editor/Common/Libraries/LAssetMetaEditsLibrary.h"
#include "Editor/Common/Libraries/LEditorTextLibrary.h"
#include "Editor/DataEditor/Objects/MDataAssetEditor.h"
#include "Editor/GraphEditor/Objects/MGraphAssetEditor.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/Thumbnails/Tools/MAssetThumbnailsTool.h"
#include "Editor/ViewportPanel/Libraries/LViewportDrawingLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportGizmoLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportMenusLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportNavigationLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportSceneLibrary.h"
#include "EditorFramework/AssetEditors/Widgets/WAssetFieldsWidget.h"
#include "EditorFramework/EditorRegistries/Registries/MAssetEditorRegistry.h"
#include "EditorFramework/Views/Libraries/LEditorViewsLibrary.h"
#include "Physics3D/Libraries/LPhysics3DDebugLibrary.h"
#include "Platform/Libraries/LPlatformShellLibrary.h"
#include "Rendering/Assets/ATextureAsset.h"
#include "Rendering/Libraries/LRenderFramesLibrary.h"
#include "Rendering/Subsystems/SRenderAssetsSubsystem.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Objects/MUIContext.h"
#include "World/Components/CStaticMeshComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Debug/Libraries/LDebugLinesLibrary.h"
#include "World/Debug/Registries/MDebugCategoryRegistry.h"
#include "World/Debug/Subsystems/SDebugDrawSubsystem.h"
#include "World/Graphs/Registries/MGraphKindRegistry.h"
#include "World/Scenes/Libraries/LSceneLibrary.h"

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

void LAssetViewerLibrary::Stop(FAssetViewerData& Data, MEditor& Editor)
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
    if (Data.GraphEditor.IsValid() && Data.GraphEditor->HasChange())
    {
        (void)Data.GraphEditor->Save();
    }
    Data.Preview.Reset();
    Data.AssetEditor.Reset();
    Data.GraphEditor.Reset();
}

void LAssetViewerLibrary::Open(FAssetViewerData& Data, MEditor& Editor, const FAssetEntry& Entry)
{
    // The asset with its file size and referrers; a mesh in its own world, a material on a ball
    const FString Name = MAssetRegistry::GetDisplayName(Entry);
    Data.Asset = Entry.Id;
    Data.Type = Entry.Type;
    Data.Fields.bReadOnly = MAssetRegistry::CheckCanChange(Entry).IsError();
    Data.FileBytes = LFileSystemLibrary::GetFileSize(Entry.File);
    Data.Users = LAssetCommandsLibrary::FindUsers(Entry.Id, Editor.GetAuthoringContext());
    Data.ReferencesAt = Editor.GetTransactions().GetChangeCount();
    ReadImport(Data, Editor);
    ReadMaterial(Data, Editor);
    const FAssetEditorDesc* const Own = Editor.GetApplication().GetRegistries().GetRegistry<MAssetEditorRegistry>().FindDesc(Entry.Type);
    if (Own != nullptr && Own->Create)
    {
        Data.AssetEditor = Own->Create(Editor, Entry.Id);
    }
    else if (Editor.GetAuthoringContext().GraphKinds->FindDesc(Entry.Type) != nullptr)
    {
        Data.AssetEditor = MakeUnique<MGraphAssetEditor>(Editor, Entry.Id);
    }
    else if (const FAssetTypeDesc* const Type = Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetAssetTypes().FindDesc(Entry.Type);
             Type != nullptr && Type->Struct != nullptr)
    {
        // A type of a project whose files hold one struct needs no window of its own
        Data.AssetEditor = MakeUnique<MDataAssetEditor>(Editor, Entry.Id);
    }
    if (Entry.Type == FAssetsAssetTypes::Mesh)
    {
        Data.Preview = MakePreview(Entry.Id, Name);
    }
    else if (LMaterialGraphViewLibrary::IsSurface(Entry.Type))
    {
        Data.Preview = MakePreview(GetShownMesh(Data), Name, LMaterialGraphViewLibrary::MakePreviewMaterial(Data, Editor));
    }
    if (Data.Preview.IsValid())
    {
        RequestShown(Data, Editor);
        Data.View.GetPane().View.SwitchView(EEditorView::Perspective, Data.View.GetPane().PictureSize);
    }
}

void LAssetViewerLibrary::ReadImport(FAssetViewerData& Data, MEditor& Editor)
{
    const FAssetEntry* const Entry = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Data.Asset);
    Data.Meta = Entry != nullptr ? LAssetFileLibrary::LoadMetaOf(Entry->File) : FAssetMeta();
    Data.bImportChanged = false;
}

TResult<FString> LAssetViewerLibrary::SaveImport(FAssetViewerData& Data, MEditor& Editor)
{
    // The head of the asset's file is read again, so only the import settings change
    Data.bImportChanged = false;
    const FString Title = GetTitle(Data, Editor);
    ENGINE_RETURN_IF_ERROR(LAssetMetaEditsLibrary::Change(Editor, Data.Asset, FString::Format("Import Settings of {}", Title), [&Data](FAssetMeta& Meta)
    {
        Meta.MeshImport = Data.Meta.MeshImport;
        Meta.TextureImport = Data.Meta.TextureImport;
    }));
    return FString::Format("Saved the import settings of {}.", Title);
}

TOptional<FAssetSizeHintView> LAssetViewerLibrary::FindSizeHint(const FAssetViewerData& Data, MEditor& Editor)
{
    const TSharedPtr<const FMeshData> Mesh =
        Data.Type == FAssetsAssetTypes::Mesh ? FindMesh(Data, Editor) : TSharedPtr<const FMeshData>();
    if (!Mesh.IsValid() || Data.Fields.bReadOnly)
    {
        return {};
    }

    return FindSizeHint(Mesh->BoundsMax - Mesh->BoundsMin);
}

TOptional<FAssetSizeHintView> LAssetViewerLibrary::FindSizeHint(const FVector& Size)
{
    // A model made in centimeters comes in a hundred times too large, and the other way around
    const float Largest = LMathLibrary::Max(Size.X, LMathLibrary::Max(Size.Y, Size.Z));
    if (Largest <= 0.0f || (Largest >= SmallestUsual && Largest <= LargestUsual))
    {
        return {};
    }
    const bool bLarge = Largest > LargestUsual;
    FAssetSizeHintView Hint;
    Hint.Text = FString::Format("It is {} {}. Is that right?", LEditorTextLibrary::FormatLength(Largest), bLarge ? "long" : "small");
    Hint.Fix = bLarge ? "Make 100 Times Smaller" : "Make 100 Times Larger";
    Hint.Factor = bLarge ? 0.01f : 100.0f;
    return Hint;
}

TResult<FString> LAssetViewerLibrary::ScaleImport(FAssetViewerData& Data, MEditor& Editor, float Factor)
{
    Data.Meta.MeshImport.Scale *= Factor;
    return SaveImport(Data, Editor);
}

void LAssetViewerLibrary::ReadMaterial(FAssetViewerData& Data, MEditor& Editor)
{
    Data.Material.Reset();
    Data.MaterialBase = FMaterial();
    Data.bMaterialChanged = false;
    Data.MaterialReadAt = Editor.GetApplication().GetSubsystem<SRenderAssetsSubsystem>().GetReloads();
    if (Data.Type != FAssetsAssetTypes::Material)
    {
        return;
    }
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const TResult<FString> Text = Registry.LoadText(Data.Asset, FAssetsAssetTypes::Material);
    FMaterial Own;
    if (Text.IsError() || LMaterialsLibrary::Read(Own, Text.GetValue(), {}).IsError())
    {
        return;
    }
    Data.Material = Own;
    Data.FileBytes = LFileSystemLibrary::GetFileSize(Registry.FindAsset(Data.Asset)->File);
    const TResult<FMaterial> Base = Own.BasedOn.IsValid() ? LMaterialsLibrary::Load(Registry, Own.BasedOn) : TResult<FMaterial>(FMaterial());
    const TResult<FMaterial> Whole = LMaterialsLibrary::Load(Registry, Data.Asset);
    if (Base.IsOk() && Whole.IsOk())
    {
        Data.Material = Whole.GetValue();
        Data.MaterialBase = Base.GetValue();
        Data.MaterialBase.BasedOn = {};
    }
}

TResult<FString> LAssetViewerLibrary::SaveMaterial(FAssetViewerData& Data, MEditor& Editor)
{
    if (!Data.Material.IsSet())
    {
        return MakeError("Only a material has these values.");
    }
    const TResult<void> Saved = WriteMaterial(Editor, Data.Asset, Data.Material.GetValue(), Data.MaterialBase);
    ReadMaterial(Data, Editor);
    if (Saved.IsError())
    {
        // The picture shows what the file still says
        if (Data.Material.IsSet())
        {
            Editor.GetApplication().GetSubsystem<SRenderAssetsSubsystem>().ShowMaterial(Data.Asset, Data.Material.GetValue());
        }
        return Saved.GetError();
    }
    return FString::Format("Saved {}.", GetTitle(Data, Editor));
}

TResult<void> LAssetViewerLibrary::WriteMaterial(MEditor& Editor, FAssetId Id, const FMaterial& Values, const FMaterial& Base)
{
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const TResult<FString> Before = Registry.LoadText(Id, FAssetsAssetTypes::Material);
    ENGINE_RETURN_IF_ERROR(LMaterialsLibrary::Save(Registry, Id, Values, Base));
    if (const TResult<FString> After = Registry.LoadText(Id, FAssetsAssetTypes::Material); Before.IsOk() && After.IsOk())
    {
        const FAssetEntry& Entry = *Registry.FindAsset(Id);
        FFileEdit Edit;
        Edit.Path = Entry.File;
        Edit.Before = *Before;
        Edit.After = *After;
        Edit.Asset = Id;
        LFileEditsLibrary::Record(Editor.GetTransactions(), FString::Format("Change {}", MAssetRegistry::GetDisplayName(Entry)), EChangeSource::Editor, {Edit}, &Registry);
    }
    return {};
}

TSharedPtr<ATextureAsset> LAssetViewerLibrary::FindPicture(const FAssetViewerData& Data, MEditor& Editor)
{
    return Data.Type == FAssetsAssetTypes::Texture ? Editor.GetTool<MAssetThumbnailsTool>().FindPicture(Data.Asset) : nullptr;
}

void LAssetViewerLibrary::ChangeMaterial(FAssetViewerData& Data, MEditor& Editor)
{
    Data.bMaterialChanged = true;
    Editor.GetApplication().GetSubsystem<SRenderAssetsSubsystem>().ShowMaterial(Data.Asset, Data.Material.GetValue());
}

void LAssetViewerLibrary::ShowOn(FAssetViewerData& Data, MEditor& Editor, EMaterialShape Shape, FAssetId Mesh)
{
    Data.Shape = Shape;
    Data.ShapeMesh = Mesh;
    RequestShown(Data, Editor);
    TArray<FEntity> Shown;
    Data.Preview->Each<CStaticMeshComponent>([&Shown](FEntity Entity, const CStaticMeshComponent&) { Shown.Add(Entity); });
    for (const FEntity Entity : Shown)
    {
        Entity.EditComponent<CStaticMeshComponent>().Mesh = GetShownMesh(Data);
    }
}

void LAssetViewerLibrary::RequestShown(const FAssetViewerData& Data, MEditor& Editor)
{
    const FAssetId Shown = GetShownMesh(Data);
    MAssetLoader& Loader = Editor.GetApplication().GetSubsystem<MAssetLoader>();
    if (LMaterialGraphViewLibrary::IsSurface(Data.Type) && Data.Shape != EMaterialShape::Mesh && !Loader.FindMeshData(Shown).IsValid())
    {
        Loader.AddMeshData(Shown, MakeShape(Data.Shape));
    }
    Editor.GetApplication().GetSubsystem<SRenderAssetsSubsystem>().RequestMesh(Shown);
    Loader.RequestMeshData(Shown);
}

FMeshData LAssetViewerLibrary::MakeShape(EMaterialShape Shape)
{
    switch (Shape)
    {
    case EMaterialShape::Cube:
        return LMeshesLibrary::MakeBox(ShapeRadius * 2.0f);
    case EMaterialShape::Plane:
        return LMeshesLibrary::MakePlane(ShapeRadius * 2.0f);
    case EMaterialShape::Cylinder:
        return LMeshesLibrary::MakeCylinder(ShapeRadius, ShapeRadius * 2.0f);
    case EMaterialShape::Sphere:
    case EMaterialShape::Mesh:
        break;
    }
    return LMeshesLibrary::MakeBall(ShapeRadius);
}

TUniquePtr<MWorld> LAssetViewerLibrary::MakePreview(FAssetId Mesh, FStringView Name, FAssetId Material)
{
    TUniquePtr<MWorld> Preview = MWorld::Create();
    const FEntity Entity = Preview->CreateEntity(Name);
    Entity.AddComponent<CTransformComponent>({});
    CStaticMeshComponent Shown;
    Shown.Mesh = Mesh;
    Shown.Material = Material;
    Entity.AddComponent(Shown);
    Preview->RefreshTransforms();
    return Preview;
}

void LAssetViewerLibrary::BeginFrame(FAssetViewerData& Data, MEditor& Editor, FVector2 Size, float Density)
{
    Data.View.GetPane().PictureSize = Size * Density;
    Data.View.Density = Density;
    Data.View.GetPane().View.Advance(LViewportNavigationLibrary::GetFrameSeconds(Editor));
    const TSharedPtr<const FMeshData> Mesh = FindMesh(Data, Editor);
    const FVector MeshSize = Mesh.IsValid() ? Mesh->BoundsMax - Mesh->BoundsMin : Data.FramedSize;
    if (MeshSize != Data.FramedSize && FrameMesh(Data, Editor, false))
    {
        Data.FramedSize = MeshSize;
    }
    const SDebugDrawSubsystem* const Debug = Editor.GetDebugDraw();
    Data.Shapes = Mesh.IsValid() ? GetShapes(*Mesh, Debug, Data.bShowSockets, Data.bShowBounds, LUILibrary::GetStyle().Colors.TextMuted)
                                 : TArray<FDebugShape>();
}

void LAssetViewerLibrary::HandleInput(FAssetViewerData& Data, MEditor& Editor, const FViewportInput& Input, bool bFrame)
{
    if (!Data.Preview.IsValid())
    {
        return;
    }
    LViewportNavigationLibrary::Navigate(Data.View, Editor, *Data.Preview, Input);
    if (bFrame)
    {
        (void)FrameMesh(Data, Editor, true);
    }
}

bool LAssetViewerLibrary::FrameMesh(FAssetViewerData& Data, MEditor& Editor, bool bSmooth)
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

TSharedPtr<const FMeshData> LAssetViewerLibrary::FindMesh(const FAssetViewerData& Data, MEditor& Editor)
{
    const FAssetId Shown = GetShownMesh(Data);
    return Shown.IsValid() ? Editor.GetApplication().GetSubsystem<MAssetLoader>().FindMeshData(Shown) : nullptr;
}

FAssetId LAssetViewerLibrary::GetShownMesh(const FAssetViewerData& Data)
{
    if (!LMaterialGraphViewLibrary::IsSurface(Data.Type))
    {
        return Data.Asset;
    }
    return Data.Shape == EMaterialShape::Mesh ? Data.ShapeMesh : GetShapeId(Data.Shape);
}

FAssetId LAssetViewerLibrary::GetShapeId(EMaterialShape Shape)
{
    const FName Names[] = {"AssetViewer.Sphere", "AssetViewer.Cube", "AssetViewer.Plane", "AssetViewer.Cylinder"};
    static_assert(GetArrayCount(Names) == GetArrayCount(MaterialShapes) && GetArrayCount(Names) == static_cast<int32>(EMaterialShape::Mesh));
    return FAssetId::FromHash(Names[static_cast<int32>(Shape)].GetTypeHash());
}

TArray<FDebugShape> LAssetViewerLibrary::GetShapes(
    const FMeshData& Mesh, const SDebugDrawSubsystem* Debug, bool bSockets, bool bBounds, FColor BoundsColor)
{
    TArray<FDebugShape> Shapes;
    if (Debug != nullptr && Debug->IsShown(MDebugCategoryRegistry::Colliders))
    {
        const FDebugCategory* const Category = Debug->FindCategory(MDebugCategoryRegistry::Colliders);
        LPhysics3DDebugLibrary::AddMeshDataCollision(Mesh, FTransform(), Category != nullptr ? Category->Color : FColor::White(), Shapes);
    }

    // Each socket: a point on top with its axes, and its name a little above it
    if (bSockets)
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
            Shapes.Add(MoveTemp(Point));
            const FVector Axes[] = {FVector::Forward(), FVector::Right(), FVector::Up()};
            for (int32 Axis = 0; Axis < 3; ++Axis)
            {
                LDebugLinesLibrary::AddLine(Shapes, LViewportGizmoLibrary::GetAxisColor(Axis), Place.Location,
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
        LDebugLinesLibrary::AddBox(Shapes, BoundsColor, (Mesh.BoundsMin + Mesh.BoundsMax) * 0.5f,
            Mesh.BoundsMax - Mesh.BoundsMin, FQuat::Identity());
    }
    return Shapes;
}

FRenderFrame LAssetViewerLibrary::MakeFrame(FAssetViewerData& Data, MEditor& Editor, const FRenderViewDesc& Mode, FColor GridColor)
{
    // The preview world has no light of its own, so it gets the fixed sun and sky
    FRenderFrame Frame = LEditorViewsLibrary::MakeFrame(*Data.Preview, Data.View.GetPane().View, Data.View.GetPane().PictureSize, Mode);

    // Nor does the air of a prefab with a sky belong behind an asset
    if (Frame.Scene.Sky.IsSet())
    {
        LEditorViewsLibrary::SetDefaultLight(Frame.Scene);
    }
    if (Data.bSceneLight)
    {
        // Its light and its air, but not the effects that play in it
        TArray<FRenderParticles> Own = MoveTemp(Frame.Scene.Particles);
        (void)LRenderFramesLibrary::AddLights(Editor.GetShownWorld(), Frame.Scene);
        Frame.Scene.Particles = MoveTemp(Own);
    }
    Frame.DebugShapes = Data.Shapes;
    if (Data.bShowGrid && Data.Preview.IsValid())
    {
        Frame.Grid = LViewportDrawingLibrary::MakeGrid(Data.View, *Data.Preview, GridColor);
    }
    return Frame;
}

TArray<FMenuItem> LAssetViewerLibrary::BuildShowMenu(const FAssetViewerData& Data, MEditor& Editor)
{
    // The viewer's own things, each named by the value its item runs with
    const EViewportAction Toggle = EViewportAction::ToggleShow;
    TArray<FMenuItem> Items = {
        LMenusLibrary::Action("Grid", Toggle, Data.bShowGrid, true, "grid"),
        LMenusLibrary::Action("Bounds", Toggle, Data.bShowBounds, true, "bounds"),
        LMaterialGraphViewLibrary::IsSurface(Data.Type) ? LMenusLibrary::Action("Checker", Toggle, Data.bShowChecker, true, "checker")
                                                 : LMenusLibrary::Action("Sockets", Toggle, Data.bShowSockets, true, "sockets"),
    };
    Items.Add(LMenusLibrary::SubmenuBegin("View Mode"));
    Items.Append(LViewportMenusLibrary::BuildModeMenu(Editor));
    Items.Add(LMenusLibrary::SubmenuEnd());
    LViewportMenusLibrary::AddDebugItems(Items, Editor);
    return Items;
}

TResult<FString> LAssetViewerLibrary::RunMenuItem(FAssetViewerData& Data, MEditor& Editor, const FMenuItem& Item)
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
    return LViewportMenusLibrary::RunMenuItem(Data.View, Editor, Item);
}

TArray<FMenuItem> LAssetViewerLibrary::BuildAssetMenu(const FAssetViewerData& Data, MEditor& Editor)
{
    TArray<FMenuItem> Items;
    Items.Add(LMenusLibrary::Command(Editor, "content.browse", FCommandArguments().SetArgument("asset", Data.Asset.ToString())));
    Items.Add(LMenusLibrary::Separator());
    Items.Add(LMenusLibrary::Action("Copy Path", EAssetViewerAction::CopyPath, false, true, {}, "Puts its path in Content on the clipboard"));
    Items.Add(LMenusLibrary::Action("Show in File Manager", EAssetViewerAction::ShowInFileManager));
    Items.Add(LMenusLibrary::Action("Open in Default App", EAssetViewerAction::OpenInApp));
    return Items;
}

TResult<FString> LAssetViewerLibrary::RunAssetMenuItem(const FAssetViewerData& Data, MEditor& Editor, const FMenuItem& Item)
{
    if (Item.Type != EMenuItemType::Action)
    {
        return LMenusLibrary::Run(Editor, Item);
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
        LUILibrary::CopyToClipboard(Registry.GetDisplayPath(*Entry));
        return FString("Copied the path.");
    case EAssetViewerAction::ShowInFileManager:
        ENGINE_RETURN_IF_ERROR(LPlatformShellLibrary::OpenFile(LPathLibrary::GetDirectory(Entry->File)));
        break;
    case EAssetViewerAction::OpenInApp:
        // The other program could save over it
        ENGINE_RETURN_IF_ERROR(MAssetRegistry::CheckCanChange(*Entry));
        ENGINE_RETURN_IF_ERROR(LPlatformShellLibrary::OpenFile(Entry->File));
        break;
    }
    return FString();
}

FString LAssetViewerLibrary::GetTitle(const FAssetViewerData& Data, MEditor& Editor)
{
    const FAssetEntry* const Entry = Data.Asset.IsValid() ? Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Data.Asset) : nullptr;
    return Entry != nullptr ? MAssetRegistry::GetDisplayName(*Entry) : FString();
}

void LAssetViewerLibrary::Refresh(FAssetViewerData& Data, MEditor& Editor)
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
        Data.GraphEditor.Reset();
        return;
    }

    // Its file may have changed outside the viewer or through undo; a change made here comes first
    SRenderAssetsSubsystem& Assets = Editor.GetApplication().GetSubsystem<SRenderAssetsSubsystem>();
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
    if (Data.GraphEditor.IsValid() && !Data.GraphEditor->HasChange()
        && (bChanges || Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetChangedAssets().Contains(Data.GraphEditor->GetAsset())))
    {
        Data.GraphEditor->Read();
    }
    LMaterialGraphViewLibrary::Refresh(Data, Editor);
    if (!bChanges)
    {
        return;
    }
    Data.ReferencesAt = Changes;
    Data.FileBytes = LFileSystemLibrary::GetFileSize(Entry->File);
    Data.Users = LAssetCommandsLibrary::FindUsers(Data.Asset, Editor.GetAuthoringContext());
}

TArray<FAssetFactSectionView> LAssetViewerLibrary::GetFacts(const FAssetViewerData& Data, MEditor& Editor)
{
    const FAssetEntry* const Entry = Data.Asset.IsValid() ? Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Data.Asset) : nullptr;
    if (Entry == nullptr)
    {
        return {};
    }
    const FString FileSize = Data.FileBytes.IsSet() ? LEditorTextLibrary::FormatBytes(Data.FileBytes.GetValue()) : FString();

    // What it is and where it lives, then what its type holds
    TArray<FAssetFactSectionView> Sections;
    const FString Folder = LPathLibrary::GetDirectory(Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetDisplayPath(*Entry));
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
        if (const TSharedPtr<ATextureAsset> Picture = FindPicture(Data, Editor); Picture.IsValid())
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
            Section.bFolded = WAssetFieldsWidget::IsFolded(Data.Fields, Section.Name);
            Shown.Add(MoveTemp(Section));
        }
    }
    return Shown;
}

FColor LAssetViewerLibrary::GetBackground()
{
    return BackgroundColor;
}

void LAssetViewerLibrary::AddFact(FAssetFactSectionView& Section, FString Label, FString Value, FString Tooltip)
{
    FAssetFactView Fact;
    Fact.Label = MoveTemp(Label);
    Fact.Value = MoveTemp(Value);
    Fact.Tooltip = MoveTemp(Tooltip);
    Section.Facts.Add(MoveTemp(Fact));
}

void LAssetViewerLibrary::AddWarning(FAssetFactSectionView& Section, FString Text)
{
    FAssetFactView Warning;
    Warning.Value = MoveTemp(Text);
    Section.Facts.Add(MoveTemp(Warning));
}

void LAssetViewerLibrary::AddSoundFacts(FAssetFactSectionView& Section, const FAssetViewerData& Data, MEditor& Editor)
{
    if (const TSharedPtr<ASoundAsset> Sound = Editor.GetTool<MAssetThumbnailsTool>().FindSound(Data.Asset); Sound.IsValid())
    {
        AddFact(Section, "Length", FString::Format("{:.2f} s", Sound->GetDuration()));
        AddFact(Section, "Channels", Sound->GetChannels() == 1 ? "Mono" : (Sound->GetChannels() == 2 ? "Stereo" : FString::Format("{}", Sound->GetChannels())));
        AddFact(Section, "Sample Rate", FString::Format("{} Hz", FString::GroupDigits(Sound->GetSampleRate())));
    }
}

void LAssetViewerLibrary::AddMeshFacts(TArray<FAssetFactSectionView>& Sections, const FMeshData& Mesh, const FAssetViewerData& Data)
{
    // Geometry: the full mesh's counts and size
    const FVector Size = Mesh.BoundsMax - Mesh.BoundsMin;
    FAssetFactSectionView Geometry = FAssetFactSectionView("Geometry");
    AddFact(Geometry, "Triangles", FString::GroupDigits(LEditorTextLibrary::CountTriangles(Mesh)));
    AddFact(Geometry, "Clusters", FString::GroupDigits(Mesh.Clusters.Num()),
        "The groups of up to 128 triangles that it draws in, those of its simpler copies included");
    AddFact(Geometry, "Draws", FString::GroupDigits(Mesh.Sections.Num()));
    AddFact(Geometry, "Images", FString::GroupDigits(LEditorTextLibrary::CountImages(Mesh)));
    AddFact(Geometry, "Nodes", FString::GroupDigits(Mesh.Nodes.Num()));
    AddFact(Geometry, "Size", LEditorTextLibrary::FormatSize(Size), "Length, width and height");
    if (Data.FileBytes.IsSet())
    {
        AddFact(Geometry, "File Size", LEditorTextLibrary::FormatBytes(Data.FileBytes.GetValue()));
    }
    Sections.Add(MoveTemp(Geometry));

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

FAssetFactSectionView LAssetViewerLibrary::MakeUsers(const FAssetViewerData& Data, MEditor& Editor)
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
        const FString Uses = LSceneLibrary::HoldsObjects(User.UserType) ? FString::FormatCount(Counts[Index], "entity", "entities")
                                                                 : FString::FormatCount(Counts[Index], "field", "fields");
        User.Tooltip = FString::Format("Open {} ({}){}{}", User.Value, Assets.GetLabel(User.UserType), LEditorTextLibrary::Separator, Uses);
    }
    for (const FUnreadAsset& Unread : Data.Users.Unread)
    {
        AddWarning(Users, FString::Format("{} cannot be read and may use it too: {}", Unread.Where, Unread.Reason));
    }
    return Users;
}
