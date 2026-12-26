#include "Assets/Images/Libraries/LImageFileLibrary.h"
#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Meshes/Libraries/LMeshesLibrary.h"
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
#include "Rendering/Objects/MRenderer.h"
#include "Rendering/Subsystems/SRenderAssetsSubsystem.h"
#include "Rendering/Types/FRenderSettings.h"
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
        TResult<TUniquePtr<MRenderer>> Made = MRenderer::Create(*Window, Settings, false);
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

    /** The window it draws for */
    TUniquePtr<MWindow> Window;

    /** The renderer; null without a GPU */
    TUniquePtr<MRenderer> Renderer;
};

TEST_CASE("A synchronous texture load joins a pending request")
{
    const FTestRenderer Test;
    if (!Test.Renderer.IsValid())
    {
        return;
    }

    const FString Directory = LPathLibrary::Combine(LFileSystemLibrary::GetTempDirectory(), FString::Format("MoonTextureTest-{}", FGuid::NewGuid()));
    REQUIRE(LFileSystemLibrary::CreateDirectories(Directory).IsOk());
    struct FCleanup final
    {
        FString Path;
        ~FCleanup() { (void)LFileSystemLibrary::DeleteDirectoryRecursively(Path); }
    } Cleanup{Directory};
    const FString File = LPathLibrary::Combine(Directory, "Pixel.asset");
    const auto SaveTexture = [](FStringView Path, const FAssetId& Id, FStringView Data)
    {
        FAssetMeta Meta;
        Meta.Id = Id;
        Meta.Type = "Texture";
        REQUIRE(LAssetFileLibrary::Save(Path, Meta, Data).IsOk());
    };
    FImage Pixel;
    Pixel.Width = 1;
    Pixel.Height = 1;
    Pixel.Pixels = {255, 0, 0, 255};
    const FString Png = LPathLibrary::Combine(Directory, "Pixel.png");
    REQUIRE(LImageFileLibrary::SavePng(Png, Pixel).IsOk());
    const FString PngData = *LFileSystemLibrary::ReadTextFile(Png);
    REQUIRE(LFileSystemLibrary::DeleteFile(Png).IsOk());
    const FAssetId Id = FAssetId::New();
    SaveTexture(File, Id, PngData);
    const FAssetId BrokenId = FAssetId::New();
    SaveTexture(LPathLibrary::Combine(Directory, "Broken.asset"), BrokenId, "not an image");
    const FAssetId PendingId = FAssetId::New();
    SaveTexture(LPathLibrary::Combine(Directory, "Pending.asset"), PendingId, PngData);
    MAssetTypeRegistry Types;
    FAssetsAssetTypes::Register(Types);
    TResult<TUniquePtr<MAssetRegistry>> Registry = MAssetRegistry::Create(Directory, Types);
    REQUIRE(Registry.IsOk());
    MJobSystem Jobs(0); // Decode completes now, but the pending request has not been published.
    MAssetLoader Loader(*Registry.GetValue(), &Jobs);
    MSession Session;
    Session.Seed(*Test.Renderer);
    Session.Seed(Jobs);
    Session.Seed(*Registry.GetValue());
    Session.Seed(Loader);
    SRenderAssetsSubsystem Assets;
    Assets.Initialize(Session);

    CHECK(Assets.RequestTexture(Id));
    CHECK(Assets.RequestTexture(Id));
    const TResult<TSharedPtr<ATextureAsset>> Loaded = Assets.LoadTexture(Id);
    REQUIRE(Loaded.IsOk());
    Assets.OnFrame(0.0f);
    CHECK(Assets.FindTexture(Id) == Loaded.GetValue());
    CHECK_FALSE(Assets.RequestTexture(Id));
    const TResult<TSharedPtr<ATextureAsset>> Again = Assets.LoadTexture(Id);
    REQUIRE(Again.IsOk());
    CHECK(Again.GetValue() == Loaded.GetValue());

    CHECK(Assets.RequestTexture(BrokenId));
    const TResult<TSharedPtr<ATextureAsset>> Failed = Assets.LoadTexture(BrokenId);
    REQUIRE(Failed.IsError());
    CHECK_FALSE(Failed.GetError().Message.IsEmpty());
    CHECK_FALSE(Assets.RequestTexture(BrokenId));

#if !ENGINE_BUILD_SHIPPING
    Registry.GetValue()->WatchFiles();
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
    Assets.RequestTexture(PendingId);
    REQUIRE(LAssetFileLibrary::SaveData(LPathLibrary::Combine(Directory, "Pending.asset"), "not an image anymore").IsOk());
    REQUIRE(Changed(PendingId));
    CHECK_FALSE(Assets.FindTexture(PendingId).IsValid());
    CHECK(Assets.LoadTexture(PendingId).IsError());

    // One that failed is asked for again once its file is good
    REQUIRE(LAssetFileLibrary::SaveData(LPathLibrary::Combine(Directory, "Broken.asset"), PngData).IsOk());
    REQUIRE(Changed(BrokenId));
    CHECK(Assets.RequestTexture(BrokenId));
    Assets.OnFrame(0.0f);
    CHECK(Assets.FindTexture(BrokenId).IsValid());

    const FString PixelAsset = LPathLibrary::Combine(Directory, "Pixel.asset");
    const FString Whole = *LFileSystemLibrary::ReadTextFile(PixelAsset);
    REQUIRE(LFileSystemLibrary::DeleteFile(PixelAsset).IsOk());
    REQUIRE(Changed(Id));
    CHECK_FALSE(Assets.FindTexture(Id).IsValid());
    CHECK(Assets.LoadTexture(Id).IsError());
    REQUIRE(LFileSystemLibrary::WriteTextFile(PixelAsset, Whole).IsOk());
    REQUIRE(Changed(Id));
    const TResult<TSharedPtr<ATextureAsset>> Restored = Assets.LoadTexture(Id);
    REQUIRE(Restored.IsOk());
    CHECK(Restored.GetValue() != Loaded.GetValue());
#endif
}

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

TEST_CASE("The smaller sizes of a changing texture are made in linear light and follow its changes")
{
    const FTestRenderer Test;
    if (!Test.Renderer.IsValid())
    {
        return;
    }
    FCodeImageTest Made(*Test.Renderer);
    FImage Checks = FCodeImageTest::MakeImage(256, 256, FColor(255, 255, 255, 255));
    for (int32 Pixel = 0; Pixel < 256 * 256; ++Pixel)
    {
        Checks.Pixels[Pixel * 4] = (Pixel % 256 + Pixel / 256) % 2 == 0 ? 255 : 0;
    }
    for (const bool bSrgb : {false, true})
    {
        TResult<TUniquePtr<ATextureAsset>> Created = Made.Renderer.CreateChangingTexture(Checks, bSrgb, true, "Checks");
        REQUIRE(Created.IsOk());

        // Half of the light, whichever way it is stored
        CHECK(LMathLibrary::Abs(FCodeImageTest::GetRed(Made.Draw(*Created.GetValue(), 4.0f), 1, 1) - 128) <= 3);
        const FImage Black = FCodeImageTest::MakeImage(256, 256, FColor(0, 0, 0, 255));
        const FImageArea Left(0, 0, 128, 256);
        REQUIRE(Made.Renderer.ChangeTexture(*Created.GetValue(), Black, TArrayView<const FImageArea>(&Left, 1)).IsOk());
        const FImage Drawn = Made.Draw(*Created.GetValue(), 4.0f);
        CHECK(FCodeImageTest::GetRed(Drawn, 0, 1) <= 2);
        CHECK(LMathLibrary::Abs(FCodeImageTest::GetRed(Drawn, 3, 1) - 128) <= 3);
    }
    CHECK(Made.Renderer.CreateChangingTexture(FImage(), true, true, "Nothing").IsError());
}

TEST_CASE("Meshes that name an image made in code stay when its pixels change, and are made again for another size")
{
    const FTestRenderer Test;
    if (!Test.Renderer.IsValid())
    {
        return;
    }
    FCodeImageTest Made(*Test.Renderer);
    const FAssetId Image = FAssetId::New();
    const auto AddBox = [&Made](const TFunction<void(FMeshMaterial&)>& SetImage)
    {
        FMeshData Box = LMeshesLibrary::MakeBox(100.0f);
        Box.Materials.SetNum(1);
        SetImage(Box.Materials[0]);
        const FAssetId Id = FAssetId::New();
        Made.Loader->AddMeshData(Id, MoveTemp(Box));
        Made.Assets.RequestMesh(Id);
        return Id;
    };

    // One asks before the image is there, one names it as color, one as weights, one in a layer, and one not at all
    const FAssetId Early = AddBox([Image](FMeshMaterial& Material) { Material.ColorMap = Image; });
    Made.Assets.OnFrame(0.0f);
    const TSharedPtr<AStaticMeshAsset> WithoutImage = Made.Assets.FindMesh(Early);
    REQUIRE(WithoutImage.IsValid());
    REQUIRE(Made.Loader->AddImage(Image, FCodeImageTest::MakeImage(16, 16, FColor(9, 9, 9, 255))).IsOk());
    Made.Assets.OnFrame(0.0f);
    CHECK(Made.Assets.FindMesh(Early) != WithoutImage);
    const TArray<FAssetId> Showing = {Early,
        AddBox([Image](FMeshMaterial& Material) { Material.ColorMap = Image; }),
        AddBox([Image](FMeshMaterial& Material) { Material.LayerWeights = Image; }),
        AddBox([Image](FMeshMaterial& Material)
    {
        Material.Layers.SetNum(1);
        Material.Layers[0].BaseColor = Image;
    })};
    const FAssetId Plain = AddBox([](FMeshMaterial&) {});
    const auto GetMeshes = [&]
    {
        TArray<TSharedPtr<AStaticMeshAsset>> Found;
        for (const FAssetId Id : Showing)
        {
            Found.Add(Made.Assets.FindMesh(Id));
            CHECK(Found.Last().IsValid());
        }
        return Found;
    };
    const TArray<TSharedPtr<AStaticMeshAsset>> First = GetMeshes();
    const TSharedPtr<AStaticMeshAsset> FirstPlain = Made.Assets.FindMesh(Plain);
    const uint32 Reloads = Made.Assets.GetReloads();

    REQUIRE(Made.Loader->ChangeImage(Image, FCodeImageTest::MakeImage(4, 4, FColor(1, 1, 1, 255)), 2, 2).IsOk());
    Made.Assets.OnFrame(0.0f);
    REQUIRE(Made.Loader->AddImage(Image, FCodeImageTest::MakeImage(16, 16, FColor(5, 5, 5, 255))).IsOk());
    Made.Assets.OnFrame(0.0f);
    CHECK(GetMeshes() == First);
    CHECK(Made.Assets.GetReloads() == Reloads);

    REQUIRE(Made.Loader->AddImage(Image, FCodeImageTest::MakeImage(32, 16, FColor(5, 5, 5, 255))).IsOk());
    Made.Assets.OnFrame(0.0f);
    const TArray<TSharedPtr<AStaticMeshAsset>> Second = GetMeshes();
    for (int32 Index = 0; Index < First.Num(); ++Index)
    {
        CHECK(Second[Index] != First[Index]);
    }
    CHECK(Made.Assets.FindMesh(Plain) == FirstPlain);
    CHECK(Made.Assets.GetReloads() > Reloads);
}
