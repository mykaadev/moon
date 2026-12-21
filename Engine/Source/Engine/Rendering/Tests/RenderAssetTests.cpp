#include "Assets/FAssetsAssetTypes.h"
#include "Assets/Library/FAssetFile.h"
#include "Assets/MAssetLoader.h"
#include "Assets/MAssetRegistry.h"
#include "Assets/MAssetTypes.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Images/Library/FImageFile.h"
#include "Jobs/MJobSystem.h"
#include "Meshes/Library/FMeshes.h"
#include "Misc/Library/FSystem.h"
#include "Platform/MWindow.h"
#include "Rendering/Data/FRenderSettings.h"
#include "Rendering/MMaterial.h"
#include "Rendering/MRenderAssets.h"
#include "Rendering/MRenderer.h"
#include "Rendering/MStaticMesh.h"
#include "Rendering/MTexture.h"
#include "Settings/MSettings.h"
#include "World/MSession.h"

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
    MSettings Settings;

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

    const FString Directory = FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("MoonTextureTest-{}", FGuid::NewGuid()));
    REQUIRE(FFileSystem::CreateDirectories(Directory).IsOk());
    struct FCleanup final
    {
        FString Path;
        ~FCleanup() { (void)FFileSystem::DeleteDirectoryRecursively(Path); }
    } Cleanup{Directory};
    const FString File = FPath::Combine(Directory, "Pixel.asset");
    const auto SaveTexture = [](FStringView Path, const FAssetId& Id, FStringView Data)
    {
        FAssetMeta Meta;
        Meta.Id = Id;
        Meta.Type = "Texture";
        REQUIRE(FAssetFile::Save(Path, Meta, Data).IsOk());
    };
    FImage Pixel;
    Pixel.Width = 1;
    Pixel.Height = 1;
    Pixel.Pixels = {255, 0, 0, 255};
    const FString Png = FPath::Combine(Directory, "Pixel.png");
    REQUIRE(FImageFile::SavePng(Png, Pixel).IsOk());
    const FString PngData = *FFileSystem::ReadTextFile(Png);
    REQUIRE(FFileSystem::DeleteFile(Png).IsOk());
    const FAssetId Id = FAssetId::New();
    SaveTexture(File, Id, PngData);
    const FAssetId BrokenId = FAssetId::New();
    SaveTexture(FPath::Combine(Directory, "Broken.asset"), BrokenId, "not an image");
    const FAssetId PendingId = FAssetId::New();
    SaveTexture(FPath::Combine(Directory, "Pending.asset"), PendingId, PngData);
    MAssetTypes Types;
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
    MRenderAssets Assets;
    Assets.Initialize(Session);

    Assets.RequestTexture(Id);
    const TResult<TSharedPtr<MTexture>> Loaded = Assets.LoadTexture(Id);
    REQUIRE(Loaded.IsOk());
    Assets.OnFrame(0.0f);
    CHECK(Assets.FindTexture(Id) == Loaded.GetValue());
    const TResult<TSharedPtr<MTexture>> Again = Assets.LoadTexture(Id);
    REQUIRE(Again.IsOk());
    CHECK(Again.GetValue() == Loaded.GetValue());

    Assets.RequestTexture(BrokenId);
    const TResult<TSharedPtr<MTexture>> Failed = Assets.LoadTexture(BrokenId);
    REQUIRE(Failed.IsError());
    CHECK_FALSE(Failed.GetError().Message.IsEmpty());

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
            FSystem::Sleep(0.05);
        }
        return false;
    };
    Assets.RequestTexture(PendingId);
    REQUIRE(FAssetFile::SaveData(FPath::Combine(Directory, "Pending.asset"), "not an image anymore").IsOk());
    REQUIRE(Changed(PendingId));
    CHECK_FALSE(Assets.FindTexture(PendingId).IsValid());
    CHECK(Assets.LoadTexture(PendingId).IsError());

    const FString PixelAsset = FPath::Combine(Directory, "Pixel.asset");
    const FString Whole = *FFileSystem::ReadTextFile(PixelAsset);
    REQUIRE(FFileSystem::DeleteFile(PixelAsset).IsOk());
    REQUIRE(Changed(Id));
    CHECK_FALSE(Assets.FindTexture(Id).IsValid());
    CHECK(Assets.LoadTexture(Id).IsError());
    REQUIRE(FFileSystem::WriteTextFile(PixelAsset, Whole).IsOk());
    REQUIRE(Changed(Id));
    const TResult<TSharedPtr<MTexture>> Restored = Assets.LoadTexture(Id);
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
    const FString Directory = FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("MoonMaterialTest-{}", FGuid::NewGuid()));
    REQUIRE(FFileSystem::CreateDirectories(Directory).IsOk());
    struct FCleanup final
    {
        FString Path;
        ~FCleanup() { (void)FFileSystem::DeleteDirectoryRecursively(Path); }
    } Cleanup{Directory};
    const auto GetPath = [&Directory](FStringView Name) { return FPath::Combine(Directory, FString::Format("{}.asset", Name)); };
    const auto SaveMaterial = [&GetPath](FStringView Name, const FAssetId& Id, FStringView Values)
    {
        FAssetMeta Meta;
        Meta.Id = Id;
        Meta.Type = "Material";
        REQUIRE(FAssetFile::Save(GetPath(Name), Meta, FString::Format("[Material]\n{}", Values)).IsOk());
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

    MAssetTypes Types;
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
    MRenderAssets Assets;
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
            FSystem::Sleep(0.05);
        }
        return false;
    };

    const TSharedPtr<MMaterial> FirstBased = Assets.FindMaterial(Based);
    const TSharedPtr<MMaterial> FirstOther = Assets.FindMaterial(Other);
    REQUIRE(FirstBased.IsValid());
    REQUIRE(FirstOther.IsValid());
    CHECK(Assets.FindMaterial(Based) == FirstBased);
    CHECK_FALSE(Assets.FindMaterial(FAssetId::New()).IsValid());

    // The main one was never asked for, yet the one based on it follows it
    REQUIRE(FAssetFile::SaveData(FPath::Combine(Directory, "Main.asset"), "[Material]\nRoughness = 0.75\n").IsOk());
    REQUIRE(Changed(Main));
    const TSharedPtr<MMaterial> SecondBased = Assets.FindMaterial(Based);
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
    REQUIRE(FAssetFile::SaveData(FPath::Combine(Directory, "Other.asset"), "[Material]\nMetallic = 0.75\n").IsOk());
    REQUIRE(Changed(Other));
    CHECK(Assets.FindMaterialValues(Other)->Metallic == 0.75f);
    CHECK(Assets.GetReloads() == 3);

    // Without its file it is gone, and comes back with it
    REQUIRE(FFileSystem::DeleteFile(GetPath("Based")).IsOk());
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
    MAssetTypes Types;
    FAssetsAssetTypes::Register(Types);
    const TUniquePtr<MAssetRegistry> Registry = MAssetRegistry::Create("RenderAssetTests-NoContent", Types).StealValue();
    MJobSystem Jobs(0);
    MAssetLoader Loader(*Registry, &Jobs);
    MSession Session;
    Session.Seed(*Test.Renderer);
    Session.Seed(Jobs);
    Session.Seed(*Registry);
    Session.Seed(Loader);
    MRenderAssets Assets;
    Assets.Initialize(Session);
    const FAssetId Id = FAssetId::New();
    Loader.AddMeshData(Id, FMeshes::MakeBox(100.0f));
    CHECK_FALSE(Assets.FindMesh(Id).IsValid());
    Assets.RequestMesh(Id);
    CHECK(Assets.FindMesh(Id).IsValid());
    CHECK_FALSE(Assets.IsLoading());
}
