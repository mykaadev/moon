#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Meshes/Libraries/LMeshesLibrary.h"
#include "Assets/Meshes/Types/FMeshCluster.h"
#include "Assets/Meshes/Types/FMeshData.h"
#include "Assets/Objects/MAssetLoader.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Core/Misc/Libraries/LSystemLibrary.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "Platform/Objects/MWindow.h"
#include "Rendering/Assets/AMaterialAsset.h"
#include "Rendering/Assets/AStaticMeshAsset.h"
#include "Rendering/Assets/ATextureAsset.h"
#include "Rendering/Libraries/LDetailRulesLibrary.h"
#include "Rendering/Objects/MInstanceScene.h"
#include "Rendering/Objects/MRenderer.h"
#include "Rendering/Registries/MDetailRulesRegistry.h"
#include "Rendering/Subsystems/SRenderAssetsSubsystem.h"
#include "Rendering/Types/FRenderSettings.h"
#include "Rendering/Types/FRendererDesc.h"
#include "Rendering/Vulkan/Objects/MVulkanAssetStore.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"
#include "World/Objects/MSession.h"

#include <doctest/doctest.h>

// An offscreen-window renderer for GPU memory tests
struct FTestRenderer final
{
public: // Functions
    /** Makes the window and the renderer */
    FTestRenderer()
    {
        FWindowDesc Desc;
        Desc.Title = "Asset test";
        Desc.Width = 64;
        Desc.Height = 64;
        Desc.bOffscreen = true;
        TResult<TUniquePtr<MWindow>> Created = MWindow::Create(Desc);
        if (Created.IsError())
        {
            MESSAGE("Offscreen window unavailable: ", Created.GetError().Message.GetCStr());
            return;
        }
        Window = Created.StealValue();
        (void)Settings.Register<FRenderSettings>();
        LDetailRulesLibrary::RegisterRules(Rules);
        TResult<TUniquePtr<MRenderer>> Made = MRenderer::Create(*Window, Settings, Rules, FRendererDesc());
        if (Made.IsError())
        {
            MESSAGE("Vulkan unavailable: ", Made.GetError().Message.GetCStr());
            return;
        }
        Renderer = Made.StealValue();
    }

public: // Variables
    /** The settings the renderer reads */
    MSettingRegistry Settings;

    /** The rules of how much detail things need, only the engine's own */
    MDetailRulesRegistry Rules;

    /** The window it draws for */
    TUniquePtr<MWindow> Window;

    /** The renderer; null without a GPU */
    TUniquePtr<MRenderer> Renderer;
};

#if !ENGINE_BUILD_SHIPPING
TEST_CASE("A changed material is a new one for every material based on it, and the others stay")
{
    const FTestRenderer Test;
    if (!Test.Renderer.IsValid())
    {
        return;
    }
    const FString Directory = LPathLibrary::Combine(LFileSystemLibrary::GetTempDirectory(), FString::Format("MoonMaterialTest-{}", FGuid::NewGuid()));
    REQUIRE(LFileSystemLibrary::CreateDirectories(Directory).IsOk());
    struct FCleanup final
    {
        FString Path;
        ~FCleanup() { (void)LFileSystemLibrary::DeleteDirectoryRecursively(Path); }
    } Cleanup{Directory};
    const auto GetPath = [&Directory](FStringView Name) { return LPathLibrary::Combine(Directory, FString::Format("{}.asset", Name)); };
    const auto SaveMaterial = [&GetPath](FStringView Name, const FAssetId& Id, FStringView Values)
    {
        FAssetMeta Meta;
        Meta.Id = Id;
        Meta.Type = "Material";
        REQUIRE(LAssetFileLibrary::Save(GetPath(Name), Meta, FString::Format("[Material]\n{}", Values)).IsOk());
    };
    const auto Write = [&SaveMaterial](FStringView Name, FStringView Values)
    {
        const FAssetId Id = FAssetId::New();
        SaveMaterial(Name, Id, Values);
        return Id;
    };
    const FAssetId Main = Write("Main", "Roughness = 0.5\n");
    const FAssetId Based = Write("Based", FString::Format("BasedOn = \"{}\"\nMetallic = 1.0\n", Main));
    const FAssetId Other = Write("Other", "Metallic = 0.5\n");

    MAssetTypeRegistry Types;
    FAssetsAssetTypes::Register(Types);
    TResult<TUniquePtr<MAssetRegistry>> Registry = MAssetRegistry::Create(Directory, Types);
    REQUIRE(Registry.IsOk());
    Registry.GetValue()->WatchFiles();
    MJobSystem Jobs(0);
    MAssetLoader Loader(*Registry.GetValue(), &Jobs);
    MSession Session;
    Session.Seed(*Test.Renderer);
    Session.Seed(Jobs);
    Session.Seed(*Registry.GetValue());
    Session.Seed(Loader);
    SRenderAssetsSubsystem Assets;
    Assets.Initialize(Session);
    const auto Changed = [&](FAssetId ChangedId)
    {
        for (int32 Attempt = 0; Attempt < 100; ++Attempt)
        {
            Registry.GetValue()->PollChanges();
            if (Registry.GetValue()->GetChangedAssets().Contains(ChangedId))
            {
                Assets.OnFrame(0.0f);
                return true;
            }
            LSystemLibrary::Sleep(0.05);
        }
        return false;
    };

    const TSharedPtr<AMaterialAsset> FirstBased = Assets.FindMaterial(Based);
    const TSharedPtr<AMaterialAsset> FirstOther = Assets.FindMaterial(Other);
    REQUIRE(FirstBased.IsValid());
    REQUIRE(FirstOther.IsValid());
    CHECK(Assets.FindMaterial(Based) == FirstBased);
    CHECK_FALSE(Assets.FindMaterial(FAssetId::New()).IsValid());

    // The main one was never asked for, yet the one based on it follows it
    REQUIRE(LAssetFileLibrary::SaveData(LPathLibrary::Combine(Directory, "Main.asset"), "[Material]\nRoughness = 0.75\n").IsOk());
    REQUIRE(Changed(Main));
    const TSharedPtr<AMaterialAsset> SecondBased = Assets.FindMaterial(Based);
    REQUIRE(SecondBased.IsValid());
    CHECK(SecondBased != FirstBased);
    CHECK(Assets.FindMaterial(Other) == FirstOther);
    CHECK(Assets.GetReloads() == 1);

    // Values that a tool tries out show without the file, until a material's file changes
    FMaterial Tried;
    Tried.Metallic = 0.25f;
    Assets.ShowMaterial(Other, Tried);
    CHECK(Assets.GetReloads() == 2);
    CHECK(Assets.FindMaterialValues(Other)->Metallic == 0.25f);
    Assets.ShowMaterial(Other, Tried);
    CHECK(Assets.GetReloads() == 2);
    REQUIRE(LAssetFileLibrary::SaveData(LPathLibrary::Combine(Directory, "Other.asset"), "[Material]\nMetallic = 0.75\n").IsOk());
    REQUIRE(Changed(Other));
    CHECK(Assets.FindMaterialValues(Other)->Metallic == 0.75f);
    CHECK(Assets.GetReloads() == 3);

    // In the next scene, what nobody holds or asks for is freed; what somebody holds stays the same
    const TWeakPtr<AMaterialAsset> Unused(Assets.FindMaterial(Other));
    const TSharedPtr<AMaterialAsset> Held = Assets.FindMaterial(Based);
    REQUIRE(Unused.Pin().IsValid());
    Assets.ReleaseUnused();
    Assets.OnFrame(60.0f);
    CHECK_FALSE(Unused.Pin().IsValid());
    CHECK(Assets.FindMaterial(Based) == Held);
    CHECK(Assets.FindMaterialValues(Other)->Metallic == 0.75f);

    // Without its file it is gone, and comes back with it
    REQUIRE(LFileSystemLibrary::DeleteFile(GetPath("Based")).IsOk());
    REQUIRE(Changed(Based));
    CHECK_FALSE(Assets.FindMaterial(Based).IsValid());
    CHECK(Assets.GetReloads() == 4);
    SaveMaterial("Based", Based, FString::Format("BasedOn = \"{}\"\n", Main));
    REQUIRE(Changed(Based));
    CHECK(Assets.FindMaterial(Based).IsValid());
}
#endif

TEST_CASE("A mesh made in code draws in the frame that asks for it, so one that replaces another leaves no gap")
{
    const FTestRenderer Test;
    if (!Test.Renderer.IsValid())
    {
        return;
    }
    MAssetTypeRegistry Types;
    FAssetsAssetTypes::Register(Types);
    const TUniquePtr<MAssetRegistry> Registry = MAssetRegistry::Create("RenderAssetTests-NoContent", Types).StealValue();
    MJobSystem Jobs(0);
    MAssetLoader Loader(*Registry, &Jobs);
    MSession Session;
    Session.Seed(*Test.Renderer);
    Session.Seed(Jobs);
    Session.Seed(*Registry);
    Session.Seed(Loader);
    SRenderAssetsSubsystem Assets;
    Assets.Initialize(Session);
    const FAssetId Id = FAssetId::New();
    Loader.AddMeshData(Id, LMeshesLibrary::MakeBox(100.0f));
    CHECK_FALSE(Assets.FindMesh(Id).IsValid());
    Assets.RequestMesh(Id);
    CHECK(Assets.FindMesh(Id).IsValid());
    CHECK_FALSE(Assets.IsLoading());
}

TEST_CASE("A plant that moves still sways in the wind")
{
    const FTestRenderer Test;
    if (!Test.Renderer.IsValid())
    {
        return;
    }
    TResult<TUniquePtr<AStaticMeshAsset>> Made = Test.Renderer->CreateMesh(LMeshesLibrary::MakeBox(100.0f), {}, {}, "Plant");
    REQUIRE(Made.IsOk());
    const TSharedPtr<const AStaticMeshAsset> Mesh = Made.StealValue();
    MInstanceScene::FMeshSection Run;
    Run.Wind.Bend = 2.0f;
    MInstanceScene Scene(1);
    MInstanceScene::FPrimitive Primitive;
    Primitive.Flags = MInstanceScene::FlagCastsShadows;
    Scene.Set(0, Mesh, nullptr, TArrayView<const MInstanceScene::FMeshSection>(&Run, 1), IndexNone, Primitive);
    REQUIRE((Scene.GetPrimitives()[0].Flags >> MInstanceScene::SwayShift) == 1);

    Primitive.Rows[0][3] = 500.0f;
    Primitive.Flags |= MInstanceScene::FlagMoved;
    REQUIRE(Scene.Move(0, *Mesh, nullptr, IndexNone, Primitive));
    CHECK(Scene.GetPrimitives()[0].Rows[0][3] == 500.0f);
    CHECK((Scene.GetPrimitives()[0].Flags >> MInstanceScene::SwayShift) == 1);
    CHECK((Scene.GetPrimitives()[0].Flags & MInstanceScene::FlagMoved) != 0);
}

TEST_CASE("A character that gets a mesh of another detail stays in the groups that culling tests")
{
    const FTestRenderer Test;
    if (!Test.Renderer.IsValid())
    {
        return;
    }
    TSharedPtr<const AStaticMeshAsset> Meshes[2];
    for (TSharedPtr<const AStaticMeshAsset>& Mesh : Meshes)
    {
        TResult<TUniquePtr<AStaticMeshAsset>> Made = Test.Renderer->CreateMesh(LMeshesLibrary::MakeBox(100.0f), {}, {}, "Character");
        REQUIRE(Made.IsOk());
        Mesh = Made.StealValue();
    }
    MInstanceScene Scene(1);
    MInstanceScene::FPrimitive Primitive;
    Primitive.Sphere[3] = 100.0f;
    const TArray<MInstanceScene::FMeshSection> Runs = MInstanceScene::MakeSections(*Meshes[0], IndexNone, nullptr);
    Scene.Set(0, Meshes[0], nullptr, Runs, IndexNone, Primitive);
    Scene.GetGroups().Update();
    Scene.ChangePosedMesh(0, Meshes[1]);
    Scene.GetGroups().Update();
    int32 Members = 0;
    for (const MSceneGroups::FGroup& Group : Scene.GetGroups().GetGroups())
    {
        Members += static_cast<int32>(Group.Count);
    }
    CHECK(Scene.GetSectionCount() > 0);
    CHECK(Members == Scene.GetSectionCount());
}

// Render assets with nothing in their content, for images and meshes made in code
struct FCodeImageTest final
{
public: // Functions
    /** Makes the render assets of Renderer */
    explicit FCodeImageTest(MRenderer& InRenderer)
        : Renderer(InRenderer), Jobs(0)
    {
        FAssetsAssetTypes::Register(Types);
        Registry = MAssetRegistry::Create("RenderAssetTests-NoContent", Types).StealValue();
        Loader = MakeUnique<MAssetLoader>(*Registry, &Jobs);
        Session.Seed(Renderer);
        Session.Seed(Jobs);
        Session.Seed(*Registry);
        Session.Seed(*Loader);
        Assets.Initialize(Session);
    }

    /** An image of Width by Height pixels of one color */
    [[nodiscard]] static FImage MakeImage(int32 Width, int32 Height, FColor Color)
    {
        FImage Image;
        Image.Width = Width;
        Image.Height = Height;
        Image.Pixels.SetNum(Width * Height * 4);
        FColor* const Pixels = reinterpret_cast<FColor*>(Image.Pixels.GetData());
        for (int32 Pixel = 0; Pixel < Width * Height; ++Pixel)
        {
            Pixels[Pixel] = Color;
        }
        return Image;
    }

    /** The window with Texture drawn over its top left Size by Size pixels */
    [[nodiscard]] FImage Draw(const ATextureAsset& Texture, float Size)
    {
        Renderer.BeginFrame(0.0f);
        Renderer.DrawTexture(Texture, FVector2(0.0f, 0.0f), FVector2(Size, Size));
        TResult<FImage> Captured = Renderer.CaptureFrame();
        Renderer.EndFrame();
        REQUIRE(Captured.IsOk());
        return Captured.StealValue();
    }

    /** The red of the pixel X, Y of Image */
    [[nodiscard]] static int32 GetRed(const FImage& Image, int32 X, int32 Y)
    {
        return Image.Pixels[(Y * Image.Width + X) * 4];
    }

public: // Variables
    /** Draws the images */
    MRenderer& Renderer;

    /** What the render assets use */
    MAssetTypeRegistry Types;
    TUniquePtr<MAssetRegistry> Registry;
    MJobSystem Jobs;
    TUniquePtr<MAssetLoader> Loader;
    MSession Session;

    /** The render assets */
    SRenderAssetsSubsystem Assets;
};

TEST_CASE("An image made in code draws at once, and the same texture shows what changes in it")
{
    const FTestRenderer Test;
    if (!Test.Renderer.IsValid())
    {
        return;
    }
    FCodeImageTest Made(*Test.Renderer);
    const FAssetId Id = FAssetId::New();
    REQUIRE(Made.Loader->AddImage(Id, FCodeImageTest::MakeImage(32, 32, FColor(200, 0, 0, 255))).IsOk());
    Made.Assets.RequestTexture(Id);
    const TSharedPtr<ATextureAsset> Texture = Made.Assets.FindTexture(Id);
    REQUIRE(Texture.IsValid());
    CHECK_FALSE(Made.Assets.IsLoading());
    CHECK(FCodeImageTest::GetRed(Made.Draw(*Texture, 32.0f), 10, 10) == 200);

    // Two parts far from each other, and only they change
    REQUIRE(Made.Loader->ChangeImage(Id, FCodeImageTest::MakeImage(4, 4, FColor(50, 0, 0, 255)), 8, 8).IsOk());
    REQUIRE(Made.Loader->ChangeImage(Id, FCodeImageTest::MakeImage(4, 4, FColor(90, 0, 0, 255)), 24, 28).IsOk());
    Made.Assets.OnFrame(0.0f);
    CHECK(Made.Assets.FindTexture(Id) == Texture);
    const FImage Drawn = Made.Draw(*Texture, 32.0f);
    CHECK(FCodeImageTest::GetRed(Drawn, 7, 8) == 200);
    CHECK(FCodeImageTest::GetRed(Drawn, 8, 8) == 50);
    CHECK(FCodeImageTest::GetRed(Drawn, 11, 11) == 50);
    CHECK(FCodeImageTest::GetRed(Drawn, 12, 11) == 200);
    CHECK(FCodeImageTest::GetRed(Drawn, 24, 28) == 90);
    CHECK(FCodeImageTest::GetRed(Drawn, 27, 31) == 90);
    CHECK(FCodeImageTest::GetRed(Drawn, 28, 31) == 200);

    // Another size, and sharp pixels: whoever holds the texture shows the new image
    FImage Sharp = FCodeImageTest::MakeImage(2, 1, FColor(10, 0, 0, 255));
    Sharp.Pixels[4] = 250;
    Sharp.bSharpPixels = true;
    REQUIRE(Made.Loader->AddImage(Id, Sharp).IsOk());
    Made.Assets.OnFrame(0.0f);
    CHECK(Made.Assets.FindTexture(Id) == Texture);
    CHECK(Texture->GetSize().X == 2.0f);
    CHECK(Texture->HasSharpPixels());
    const FImage Squares = Made.Draw(*Texture, 32.0f);
    CHECK(FCodeImageTest::GetRed(Squares, 15, 5) == 10);
    CHECK(FCodeImageTest::GetRed(Squares, 16, 5) == 250);

    // Many changes while no frame draws end as the last one
    REQUIRE(Made.Loader->AddImage(Id, FCodeImageTest::MakeImage(1024, 1024, FColor(1, 0, 0, 255))).IsOk());
    for (int32 Change = 0; Change < 40; ++Change)
    {
        const FColor Color(static_cast<uint8>(100 + Change), 0, 0, 255);
        REQUIRE(Made.Loader->AddImage(Id, FCodeImageTest::MakeImage(1024, 1024, Color)).IsOk());
        Made.Assets.OnFrame(0.0f);
    }
    CHECK(FCodeImageTest::GetRed(Made.Draw(*Texture, 32.0f), 20, 20) == 139);

    // It goes with its last holder, and what waits to be copied into it goes too
    Made.Loader->Acquire(Id);
    REQUIRE(Made.Loader->ChangeImage(Id, FCodeImageTest::MakeImage(4, 4, FColor(50, 0, 0, 255)), 8, 8).IsOk());
    Made.Assets.OnFrame(0.0f);
    Made.Loader->Release(Id);
    Made.Assets.OnFrame(0.0f);
    CHECK_FALSE(Made.Assets.FindTexture(Id).IsValid());
    CHECK(Made.Assets.LoadTexture(Id).IsError());
}

TEST_CASE("Meshes with the same triangles share their place, and a page goes with its last mesh")
{
    TResult<TUniquePtr<MVulkanDevice>> Created = MVulkanDevice::Create(nullptr, FRendererDesc());
    if (Created.IsError())
    {
        MESSAGE("Vulkan unavailable: ", Created.GetError().Message.GetCStr());
        return;
    }
    const TUniquePtr<MVulkanDevice> Device = Created.StealValue();
    const TUniquePtr<MVulkanAssetStore> Store = MVulkanAssetStore::Create(*Device).StealValue();

    // Each fills the indices of a page
    FMeshData Mesh;
    Mesh.Vertices.SetNum(3);
    Mesh.Indices.SetNum(4 * 1024 * 1024);
    const auto Place = [&Store, &Mesh](uint64 Shape)
    {
        return Store->AllocateMesh(Mesh, {}, Shape).StealValue();
    };
    TSharedPtr<const FMeshRange> First = Place(5);
    TSharedPtr<const FMeshRange> Second = Place(5);
    TSharedPtr<const FMeshRange> Other = Place(0);
    CHECK(First == Second);
    CHECK(Other->Page != First->Page);

    // One lets go while the other still draws
    const int32 Page = First->Page;
    Store->ReleaseLater(MoveTemp(First));
    Device->CollectGarbage(UINT64_MAX);
    CHECK(Store->GetMeshPages()[Page].IsValid());
    Store->ReleaseLater(MoveTemp(Second));
    Device->CollectGarbage(UINT64_MAX);
    CHECK_FALSE(Store->GetMeshPages()[Page].IsValid());
    CHECK(Store->GetMeshPages()[Other->Page].IsValid());

    // The empty place is taken again, by a mesh that is new
    TSharedPtr<const FMeshRange> New = Place(5);
    CHECK(New->Page == Page);
    Store->ReleaseLater(MoveTemp(New));
    Store->ReleaseLater(MoveTemp(Other));
}
