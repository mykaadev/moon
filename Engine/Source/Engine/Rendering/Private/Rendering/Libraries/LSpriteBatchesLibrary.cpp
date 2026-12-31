#include "Rendering/Libraries/LSpriteBatchesLibrary.h"

#include "World/Sprites/Types/FSpritePose.h"

TArray<FSpriteBatch> LSpriteBatchesLibrary::MakeBatches(TArrayView<const FRenderSprite> Sprites)
{
    TArray<FSpriteBatch> Batches;
    for (int32 Index = 0; Index < Sprites.Num(); ++Index)
    {
        if (!Batches.IsEmpty() && Batches.Last().Texture == Sprites[Index].Texture && Batches.Last().bLit == Sprites[Index].bLit
            && Batches.Last().Fog == Sprites[Index].Fog)
        {
            ++Batches.Last().Count;
            continue;
        }
        FSpriteBatch Batch;
        Batch.Texture = Sprites[Index].Texture;
        Batch.bLit = Sprites[Index].bLit;
        Batch.Fog = Sprites[Index].Fog;
        Batch.First = Index;
        Batch.Count = 1;
        Batches.Add(Batch);
    }
    return Batches;
}

void LSpriteBatchesLibrary::AddSprite(TArray<FRenderVertex>& Vertices, TArray<int32>& Indices, const FRenderSprite& Sprite,
    const FCameraView& Camera, FVector2 OutputSize, FVector2 TextureSize)
{
    // The region, or the whole texture, as coordinates from 0 to 1
    FVector2 Min = FVector2(0.0f, 0.0f);
    FVector2 Max = FVector2(1.0f, 1.0f);
    if (Sprite.RegionSize.X > 0.0f && Sprite.RegionSize.Y > 0.0f && TextureSize.X > 0.0f && TextureSize.Y > 0.0f)
    {
        Min = FVector2(Sprite.RegionPosition.X / TextureSize.X, Sprite.RegionPosition.Y / TextureSize.Y);
        Max = FVector2((Sprite.RegionPosition.X + Sprite.RegionSize.X) / TextureSize.X,
            (Sprite.RegionPosition.Y + Sprite.RegionSize.Y) / TextureSize.Y);
    }

    if (Sprite.Pose.IsValid())
    {
        AddPosed(Vertices, Indices, Sprite, Camera, OutputSize, Min, Max);
        return;
    }

    // The sprite's right and up on the screen, turned counterclockwise by its angle
    const FVector2 Center = Camera.PlaneToScreen(Sprite.Center, OutputSize);
    const FVector2 Half = Sprite.Size * (Camera.PixelsPerCentimeter * 0.5f);

    // Nothing of it reaches the picture, whichever way it is turned
    const float Reach = Half.Length();
    if (Center.X < -Reach || Center.Y < -Reach || Center.X > OutputSize.X + Reach || Center.Y > OutputSize.Y + Reach)
    {
        return;
    }
    const float Cosine = LMathLibrary::Cos(Sprite.Angle);
    const float Sine = LMathLibrary::Sin(Sprite.Angle);
    const FVector2 Right = FVector2(Cosine, -Sine) * Half.X;
    const FVector2 Up = FVector2(-Sine, -Cosine) * Half.Y;

    // Clockwise from the top left corner
    const int32 First = Vertices.Num();
    FRenderVertex Vertex;
    Vertex.Color = Sprite.Tint;
    Vertex.Position = Center - Right + Up;
    Vertex.TextureCoordinate = Min;
    Vertices.Add(Vertex);
    Vertex.Position = Center + Right + Up;
    Vertex.TextureCoordinate = FVector2(Max.X, Min.Y);
    Vertices.Add(Vertex);
    Vertex.Position = Center + Right - Up;
    Vertex.TextureCoordinate = Max;
    Vertices.Add(Vertex);
    Vertex.Position = Center - Right - Up;
    Vertex.TextureCoordinate = FVector2(Min.X, Max.Y);
    Vertices.Add(Vertex);
    for (const int32 Corner : {0, 1, 2, 0, 2, 3})
    {
        Indices.Add(First + Corner);
    }
}

void LSpriteBatchesLibrary::AddPosed(TArray<FRenderVertex>& Vertices, TArray<int32>& Indices, const FRenderSprite& Sprite, const FCameraView& Camera,
    FVector2 OutputSize, FVector2 Min, FVector2 Max)
{
    const FSpritePose& Pose = *Sprite.Pose;
    const int32 First = Vertices.Num();
    for (int32 Index = 0; Index < Pose.Points.Num(); ++Index)
    {
        const FVector2 Share = FVector2(static_cast<float>(Index % Pose.Columns) / static_cast<float>(Pose.Columns - 1),
            static_cast<float>(Index / Pose.Columns) / static_cast<float>(Pose.Rows - 1));
        const auto Shade = [&Pose, Index](uint8 Channel) { return static_cast<uint8>(static_cast<float>(Channel) * Pose.Shades[Index] + 0.5f); };
        FRenderVertex& Vertex = Vertices.Emplace();
        Vertex.Position = Camera.PlaneToScreen(Pose.Points[Index], OutputSize);
        Vertex.TextureCoordinate = Min + (Max - Min) * Share;
        Vertex.Color = FColor(Shade(Sprite.Tint.R), Shade(Sprite.Tint.G), Shade(Sprite.Tint.B), Sprite.Tint.A);
    }
    for (int32 Row = 0; Row + 1 < Pose.Rows; ++Row)
    {
        for (int32 Column = 0; Column + 1 < Pose.Columns; ++Column)
        {
            const int32 Corner = First + Row * Pose.Columns + Column;
            for (const int32 Index : {Corner, Corner + 1, Corner + 1 + Pose.Columns, Corner, Corner + 1 + Pose.Columns, Corner + Pose.Columns})
            {
                Indices.Add(Index);
            }
        }
    }
}

void LSpriteBatchesLibrary::AddParticles(TArray<FRenderVertex>& Vertices, TArray<int32>& Indices, const FRenderParticles& Particles,
    const FScenePlane& Plane, const FCameraView& Camera, FVector2 OutputSize)
{
    if (Particles.bRibbon)
    {
        AddRibbons(Vertices, Indices, Particles, Plane, Camera, OutputSize);
        return;
    }
    const TArray<FRenderParticle>& Each = *Particles.Each;
    const int32 Pictures = Particles.Columns * Particles.Rows;
    const FVector2 Cell = FVector2(1.0f / static_cast<float>(Particles.Columns), 1.0f / static_cast<float>(Particles.Rows));
    const float Scale = Camera.PixelsPerCentimeter * 0.5f;
    Vertices.Reserve(Vertices.Num() + Each.Num() * 4);
    Indices.Reserve(Indices.Num() + Each.Num() * 6);
    for (const FRenderParticle& Particle : Each)
    {
        // Its up on the screen, whose Y points down: turned, or along the way it is stretched. One that faces a way of its own is seen
        // from the side, so it looks narrower
        const float Turn = static_cast<float>(Particle.Turn) * (2.0f * LMathLibrary::Pi / 65536.0f);
        const float Sine = LMathLibrary::Sin(Turn);
        const float Cosine = LMathLibrary::Cos(Turn);
        FVector2 Up = FVector2(-Sine, -Cosine);
        const float Height = Particle.Size * Scale;
        const float Width = Height * Particles.Aspect;
        FVector2 Right;
        if (Particles.bFaces)
        {
            FVector Side;
            FVector Top;
            Particle.GetSides(Side, Top);
            const FVector2 SideSeen = Plane.ToPlane(Side * Cosine + Top * Sine);
            const FVector2 TopSeen = Plane.ToPlane(Top * Cosine - Side * Sine);
            Right = FVector2(SideSeen.X, -SideSeen.Y);
            Up = FVector2(TopSeen.X, -TopSeen.Y);
        }
        else if (Particle.Stretch != 0)
        {
            const FVector2 Along = Plane.ToPlane(Particle.GetAlong());
            const float Length = Along.Length();
            Up = Length > 1.0e-3f ? FVector2(Along.X / Length, -Along.Y / Length) : Up;
        }
        Right = (Particles.bFaces ? Right : FVector2(-Up.Y, Up.X)) * Width;
        Up = Up * (Height * (1.0f + static_cast<float>(Particle.Stretch) / 256.0f));
        const FVector2 Center = Camera.PlaneToScreen(Plane.ToPlane(Particle.Position), OutputSize);
        const int32 Picture = (Particle.Frame >> 8) % Pictures;
        const FVector2 Min = FVector2(static_cast<float>(Picture % Particles.Columns) * Cell.X, static_cast<float>(Picture / Particles.Columns) * Cell.Y);
        const FVector2 Max = Min + Cell;
        const FColor Color = FColor(static_cast<uint8>(Particle.Color & 0xFF), static_cast<uint8>((Particle.Color >> 8) & 0xFF),
            static_cast<uint8>((Particle.Color >> 16) & 0xFF), static_cast<uint8>(Particle.Color >> 24));
        const int32 First = Vertices.Num();
        Vertices.Emplace(FRenderVertex(Center - Right + Up, Color, Min));
        Vertices.Emplace(FRenderVertex(Center + Right + Up, Color, FVector2(Max.X, Min.Y)));
        Vertices.Emplace(FRenderVertex(Center + Right - Up, Color, Max));
        Vertices.Emplace(FRenderVertex(Center - Right - Up, Color, FVector2(Min.X, Max.Y)));
        for (const int32 Corner : {0, 1, 2, 0, 2, 3})
        {
            Indices.Add(First + Corner);
        }
    }
}

void LSpriteBatchesLibrary::AddRibbons(TArray<FRenderVertex>& Vertices, TArray<int32>& Indices, const FRenderParticles& Particles,
    const FScenePlane& Plane, const FCameraView& Camera, FVector2 OutputSize)
{
    // A piece is cut where its texture starts again, at most this many times
    static constexpr int32 MostCuts = 64;
    struct FEnd final
    {
        FVector2 Middle;
        FVector2 Aside;
        float Colors[4] = {};
        float Along = 0.0f;
    };
    const TArray<FRenderParticle>& Each = *Particles.Each;
    const float Scale = Camera.PixelsPerCentimeter * 0.5f;
    const auto MakeEnd = [&Particles, &Plane, &Camera, OutputSize, Scale](const FRenderParticle& Particle)
    {
        const FVector2 Way = Plane.ToPlane(Particle.GetAlong());
        const FVector2 Across = Particles.bFaces ? FVector2(Way.X, -Way.Y) : FVector2(Way.Y, Way.X);
        const float Length = Particles.bFaces ? 1.0f : LMathLibrary::Max(Across.Length(), 1.0e-3f);
        FEnd End;
        End.Middle = Camera.PlaneToScreen(Plane.ToPlane(Particle.Position), OutputSize);
        End.Aside = Across * (Particle.Size * Scale / Length);
        End.Along = Particle.GetPlaceAlong();
        for (int32 Channel = 0; Channel < 4; ++Channel)
        {
            End.Colors[Channel] = static_cast<float>((Particle.Color >> (Channel * 8)) & 0xFF);
        }
        return End;
    };
    const auto Add = [&Vertices](const FEnd& From, const FEnd& To, float Share, float Place)
    {
        const FVector2 Middle = From.Middle + (To.Middle - From.Middle) * Share;
        const FVector2 Aside = From.Aside + (To.Aside - From.Aside) * Share;
        uint8 Colors[4] = {};
        for (int32 Channel = 0; Channel < 4; ++Channel)
        {
            Colors[Channel] = static_cast<uint8>(LMathLibrary::Lerp(From.Colors[Channel], To.Colors[Channel], Share) + 0.5f);
        }
        const FColor Color = FColor(Colors[0], Colors[1], Colors[2], Colors[3]);
        Vertices.Emplace(FRenderVertex(Middle - Aside, Color, FVector2(Place, 0.0f)));
        Vertices.Emplace(FRenderVertex(Middle + Aside, Color, FVector2(Place, 1.0f)));
    };
    const bool bTexture = Particles.Texture.IsValid();
    for (int32 Index = 0; Index < Each.Num(); ++Index)
    {
        if (Each[Index].Stretch == 0)
        {
            continue;
        }
        const FEnd From = MakeEnd(Each[Index]);
        const FEnd To = MakeEnd(Each[Index + Each[Index].Stretch]);
        const float Length = To.Along - From.Along;
        float Start = From.Along;
        for (int32 Cut = 0; Cut < MostCuts && (Cut == 0 || Start < To.Along); ++Cut)
        {
            // The dot is soft at its middle line too, which is what a band without a texture shows
            const float Whole = LMathLibrary::Floor(Start);
            const float End = bTexture && Length > 0.0f ? LMathLibrary::Min(Whole + 1.0f, To.Along) : To.Along;
            const float Shares[2] = {Length > 0.0f ? (Start - From.Along) / Length : 0.0f, Length > 0.0f ? (End - From.Along) / Length : 1.0f};
            const int32 First = Vertices.Num();
            Add(From, To, Shares[0], bTexture ? Start - Whole : 0.5f);
            Add(From, To, Shares[1], bTexture ? End - Whole : 0.5f);
            for (const int32 Corner : {0, 1, 3, 0, 3, 2})
            {
                Indices.Add(First + Corner);
            }
            Start = End;
        }
    }
}
