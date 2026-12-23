#include "Behaviors/MPaintedMap.h"

#include "Assets/MAssetLoader.h"
#include "Components/Data/Components.h"
#include "Images/Library/FImages.h"
#include "Meshes/Library/FMeshes.h"
#include "Terrain/Components/TerrainComponents.h"
#include "World/MWorld.h"

static constexpr FLogCategory LogPaintedMap = FLogCategory("Sandbox");

void MPaintedMap::OnStart()
{
    Loader = GetWorld().FindSubsystem<MAssetLoader>();
    if (Loader == nullptr)
    {
        return;
    }

    // Dark at first, as ground nobody has seen
    FImage Dark;
    Dark.Width = Size;
    Dark.Height = Size;
    Dark.bSharpPixels = bSharpPixels;
    Dark.Pixels.SetNum(Size * Size * 4);
    for (int32 Pixel = 0; Pixel < Size * Size; ++Pixel)
    {
        Dark.Pixels[Pixel * 4] = 40;
        Dark.Pixels[Pixel * 4 + 1] = 50;
        Dark.Pixels[Pixel * 4 + 2] = 70;
        Dark.Pixels[Pixel * 4 + 3] = 255;
    }
    Image = FAssetId::New();
    Loader->Acquire(Image);
    if (const TResult<void> Added = Loader->AddImage(Image, MoveTemp(Dark)); Added.IsError())
    {
        FLog::Error(LogPaintedMap, "The painted map is missing: {}", Added.GetError().Message);
        return;
    }
    if (GetEntity().HasComponent<FTerrainComponent>())
    {
        GetEntity().EditComponent<FTerrainComponent>().ColorMap = Image;
    }

    FMeshData Mesh = FMeshes::MakeBall(1500.0f);
    Mesh.Materials.SetNum(FMath::Max(Mesh.Materials.Num(), 1));
    Mesh.Materials[0].ColorMap = Image;
    Ball = FAssetId::New();
    Loader->Acquire(Ball);
    Loader->AddMeshData(Ball, MoveTemp(Mesh));
    MEntity Shown = GetWorld().CreateEntity("Painted Ball");
    Shown.AddComponent<FTransformComponent>().Local.Location = FVector(-10000.0f, 5500.0f, 1500.0f);
    Shown.AddComponent<FStaticMeshComponent>().Mesh = Ball;
}

void MPaintedMap::OnFixedUpdate(float)
{
    if (Loader == nullptr || Loader->FindImage(Image) == nullptr)
    {
        return;
    }

    // A circle that slowly gets wider
    const float Turn = static_cast<float>(Dabs) * 0.12f;
    const float Reach = static_cast<float>(Size) * (0.15f + 0.02f * Turn);
    const float Middle = static_cast<float>(Size) * 0.5f;
    Paint(static_cast<int32>(Middle + FMath::Cos(Turn) * Reach), static_cast<int32>(Middle + FMath::Sin(Turn) * Reach));
    ++Dabs;
}

void MPaintedMap::OnDestroy()
{
    if (Loader != nullptr)
    {
        Loader->Release(Image);
        Loader->Release(Ball);
    }
}

void MPaintedMap::Paint(int32 X, int32 Y)
{
    // Only the square around the brush is read, painted and sent to the GPU
    const FImage& Whole = *Loader->FindImage(Image);
    TResult<FImage> Part = FImages::Crop(Whole, X - Radius, Y - Radius, Radius * 2, Radius * 2);
    if (Part.IsError())
    {
        return;
    }
    const int32 Left = FMath::Max(X - Radius, 0);
    const int32 Top = FMath::Max(Y - Radius, 0);
    static constexpr float Seen[] = {240.0f, 225.0f, 190.0f};
    for (int32 Pixel = 0; Pixel < Part->Width * Part->Height; ++Pixel)
    {
        const float Across = static_cast<float>(Left + Pixel % Part->Width - X);
        const float Down = static_cast<float>(Top + Pixel / Part->Width - Y);
        const float Share = FMath::Clamp(2.0f - 2.0f * FMath::Sqrt(Across * Across + Down * Down) / static_cast<float>(Radius), 0.0f, 1.0f);
        for (int32 Channel = 0; Channel < 3; ++Channel)
        {
            uint8& Value = Part->Pixels[Pixel * 4 + Channel];
            Value = static_cast<uint8>(FMath::Lerp(static_cast<float>(Value), Seen[Channel], Share) + 0.5f);
        }
    }
    (void)Loader->ChangeImage(Image, *Part, Left, Top);
}
