#include "Assets/FAssetsAssetTypes.h"
#include "Assets/MAssetLoader.h"
#include "Assets/MAssetRegistry.h"
#include "Assets/MAssetTypes.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Images/Library/FImageFile.h"
#include "Jobs/MJobSystem.h"
#include "Misc/Library/FSystem.h"
#include "Platform/MWindow.h"
#include "Rendering/Data/FRenderSettings.h"
#include "Rendering/MMaterial.h"
#include "Rendering/MRenderAssets.h"
#include "Rendering/MRenderer.h"
#include "Rendering/MTexture.h"
#include "Settings/MSettings.h"
#include "World/MSession.h"

#include <doctest/doctest.h>

// A renderer of an offscreen window, as a test of what is in GPU memory needs; Renderer is null, and the reason is
// printed, where there is no window or no GPU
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
    const FString File = FPath::Combine(Directory, "Pixel.png");
    FImage Pixel;
    Pixel.Width = 1;
    Pixel.Height = 1;
    Pixel.Pixels = {255, 0, 0, 255};
    REQUIRE(FImageFile::SavePng(File, Pixel).IsOk());
    const FAssetId Id = FAssetId::New();
    REQUIRE(FFileSystem::WriteTextFile(File + ".meta", FString::Format("[Asset]\nId = \"{}\"\nType = \"Texture\"\n", Id)).IsOk());
    const FAssetId BrokenId = FAssetId::New();
    const FString BrokenFile = FPath::Combine(Directory, "Broken.png");
    REQUIRE(FFileSystem::WriteTextFile(BrokenFile, "not an image").IsOk());
    REQUIRE(FFileSystem::WriteTextFile(BrokenFile + ".meta", FString::Format("[Asset]\nId = \"{}\"\nType = \"Texture\"\n", BrokenId)).IsOk());
    const FAssetId PendingId = FAssetId::New();
    const FString PendingFile = FPath::Combine(Directory, "Pending.png");
    REQUIRE(FImageFile::SavePng(PendingFile, Pixel).IsOk());
    REQUIRE(FFileSystem::WriteTextFile(PendingFile + ".meta", FString::Format("[Asset]\nId = \"{}\"\nType = \"Texture\"\n", PendingId)).IsOk());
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
    REQUIRE(FFileSystem::WriteTextFile(PendingFile, "not an image anymore").IsOk());
    REQUIRE(Changed(PendingId));
    CHECK_FALSE(Assets.FindTexture(PendingId).IsValid());
    CHECK(Assets.LoadTexture(PendingId).IsError());

    REQUIRE(FFileSystem::DeleteFile(File).IsOk());
    REQUIRE(Changed(Id));
    CHECK_FALSE(Assets.FindTexture(Id).IsValid());
    CHECK(Assets.LoadTexture(Id).IsError());
    REQUIRE(FImageFile::SavePng(File, Pixel).IsOk());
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
    const auto GetPath = [&Directory](FStringView Name) { return FPath::Combine(Directory, FString::Format("{}.material", Name)); };
    const auto Write = [&GetPath](FStringView Name, FStringView Values)
    {
        const FAssetId Id = FAssetId::New();
        REQUIRE(FFileSystem::WriteTextFile(GetPath(Name), FString::Format("[Material]\n{}", Values)).IsOk());
        REQUIRE(FFileSystem::WriteTextFile(GetPath(Name) + ".meta", FString::Format("[Asset]\nId = \"{}\"\nType = \"Material\"\n", Id)).IsOk());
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
    REQUIRE(FFileSystem::WriteTextFile(GetPath("Main"), "[Material]\nRoughness = 0.75\n").IsOk());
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
    REQUIRE(FFileSystem::WriteTextFile(GetPath("Other"), "[Material]\nMetallic = 0.75\n").IsOk());
    REQUIRE(Changed(Other));
    CHECK(Assets.FindMaterialValues(Other)->Metallic == 0.75f);
    CHECK(Assets.GetReloads() == 3);

    // Without its file it is gone, and comes back with it
    REQUIRE(FFileSystem::DeleteFile(GetPath("Based")).IsOk());
    REQUIRE(Changed(Based));
    CHECK_FALSE(Assets.FindMaterial(Based).IsValid());
    CHECK(Assets.GetReloads() == 4);
    REQUIRE(FFileSystem::WriteTextFile(GetPath("Based"), FString::Format("[Material]\nBasedOn = \"{}\"\n", Main)).IsOk());
    REQUIRE(Changed(Based));
    CHECK(Assets.FindMaterial(Based).IsValid());
}
#endif
