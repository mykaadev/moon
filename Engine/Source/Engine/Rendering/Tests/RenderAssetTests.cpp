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
#include "Rendering/MRenderAssets.h"
#include "Rendering/MRenderer.h"
#include "Rendering/MTexture.h"
#include "Settings/MSettings.h"
#include "World/MSession.h"

#include <doctest/doctest.h>

TEST_CASE("A synchronous texture load joins a pending request")
{
    TResult<TUniquePtr<MWindow>> Window = MWindow::Create({.Title = "Texture test", .Width = 64, .Height = 64, .bOffscreen = true});
    if (Window.IsError())
    {
        MESSAGE("Offscreen window unavailable: ", Window.GetError().Message.GetCStr());
        return;
    }
    MSettings Settings;
    (void)Settings.Register<FRenderSettings>({.Prefix = "r", .Section = "Rendering"});
    TResult<TUniquePtr<MRenderer>> Renderer = MRenderer::Create(*Window.GetValue(), Settings, false);
    if (Renderer.IsError())
    {
        MESSAGE("Vulkan unavailable: ", Renderer.GetError().Message.GetCStr());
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
    Session.Seed(*Renderer.GetValue());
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
