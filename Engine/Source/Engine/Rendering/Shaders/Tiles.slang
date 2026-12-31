// The chunks of a grid of tiles: one quad for each, whose pixels look up their cell and then its picture

import Bumps;
import Common;
import FlatFog;
import Tonemappers;

struct FTileChunk
{
    // Where its bottom left is, in cells
    int2 Place;

    // Where its cells start
    uint FirstCell;
    uint Unused;
};

struct FTileConstants
{
    // The chunks in view, and the cells of all of them
    FTileChunk* Chunks;
    uint* Cells;

    // The bottom left of the cell 0, 0 in clip space without depth, and how one cell to the right and one up move a point there
    float3 Origin;
    uint Texture;
    float3 Right;

    // The picture of the light on them, among all textures; 0 for what shows as it is
    uint Light;
    float3 Up;

    // Multiplies the texture: eight bits per channel, red lowest
    uint Tint;

    // The size of a picture, the way from one to the next, where the first starts, and the size of a pixel, as shares of the texture
    float2 PictureSize;
    float2 Step;
    float2 First;
    float2 Pixel;

    // How many pictures a row of the texture has, and how many there are
    uint Columns;
    uint Count;

    // The texture that holds the bumps, among all textures; 0 for flat tiles
    uint NormalMap;

    // The fog over them, for FragmentInFog
    uint FogLooks;
    float3 FogColor;
    float Fog;
};

[[vk::push_constant]]
ConstantBuffer<FTileConstants> Constants;

// As FRenderTileChunk::Across says
static const int Across = 32;

// The bits of a cell, as FRenderTileChunk::Cells says
static const uint NumberBits = 0x1FFFFFFF;
static const uint MirroredBit = 1u << 31;
static const uint UpsideDownBit = 1u << 30;
static const uint TurnedBit = 1u << 29;

struct FTileOutput
{
    float4 Position : SV_Position;

    // Where it is in the chunk, in cells
    float2 Place : TEXCOORD0;

    // Where it is on the picture of the light, times w
    float3 Screen : TEXCOORD1;
    nointerpolation uint FirstCell : CELL;
};

[shader("vertex")]
FTileOutput VertexMain(uint Vertex : SV_VertexID, uint Instance : SV_InstanceID)
{
    const FTileChunk Chunk = Constants.Chunks[Instance];
    FTileOutput Output;
    Output.Place = float2(Vertex & 1, Vertex >> 1) * float(Across);
    const float2 Cell = float2(Chunk.Place) + Output.Place;
    const float3 Clip = Constants.Origin + Constants.Right * Cell.x + Constants.Up * Cell.y;
    Output.Position = float4(Clip.xy, 0.0, Clip.z);
    Output.Screen = float3(Clip.xy * 0.5 + Clip.z * 0.5, Clip.z);
    Output.FirstCell = Chunk.FirstCell;
    return Output;
}

// Where a pixel reads the texture
struct FTexturePlace
{
    // The place, and how far it goes for one pixel to the right and one down
    float2 At;
    float2 AcrossX;
    float2 AcrossY;

    // True when the cell has no tile
    bool bEmpty;

    // What Texture has there; clear for an empty cell
    float4 Sample(uint Texture)
    {
        return bEmpty ? float4(0.0) : Textures[NonUniformResourceIndex(Texture)].SampleGrad(At, AcrossX, AcrossY);
    }
};

// Finds Place of the chunk whose cells start at FirstCell on the texture
FTexturePlace FindOnTexture(float2 Place, uint FirstCell)
{
    FTexturePlace Found;
    const int2 Cell = clamp(int2(floor(Place)), int2(0), int2(Across - 1));
    const uint Tile = Constants.Cells[FirstCell + uint(Cell.y * Across + Cell.x)];
    const uint Number = Tile & NumberBits;
    Found.bEmpty = Number == 0 || Number > Constants.Count;

    // Pictures count down where cells count up
    const float2 Way = float2((Tile & MirroredBit) != 0 ? -1.0 : 1.0, (Tile & UpsideDownBit) != 0 ? 1.0 : -1.0);
    const float2 Turned = (Place - float2(Cell) - 0.5) * Way + 0.5;
    const float2 AlongX = ddx(Place) * Way;
    const float2 AlongY = ddy(Place) * Way;
    const bool bTurned = (Tile & TurnedBit) != 0;
    const float2 Inside = bTurned ? Turned.yx : Turned;
    Found.AcrossX = (bTurned ? AlongX.yx : AlongX) * Constants.PictureSize;
    Found.AcrossY = (bTurned ? AlongY.yx : AlongY) * Constants.PictureSize;

    // It keeps half a pixel of the level that it reads away from the border, so that nothing of the next picture shows
    const float2 PixelsX = Found.AcrossX / Constants.Pixel;
    const float2 PixelsY = Found.AcrossY / Constants.Pixel;
    const float Level = max(sqrt(max(dot(PixelsX, PixelsX), dot(PixelsY, PixelsY))), 1.0);
    const float2 Border = min(0.5 * Level * Constants.Pixel, 0.5 * Constants.PictureSize);
    const float2 Corner = Constants.First + float2((Number - 1) % Constants.Columns, (Number - 1) / Constants.Columns) * Constants.Step;
    Found.At = Corner + clamp(Inside * Constants.PictureSize, Border, Constants.PictureSize - Border);
    return Found;
}

// The tint, as numbers from 0 to 1
float4 GetTint()
{
    return float4(Constants.Tint & 0xFF, (Constants.Tint >> 8) & 0xFF, (Constants.Tint >> 16) & 0xFF, Constants.Tint >> 24) / 255.0;
}

[shader("fragment")]
float4 FragmentMain(FTileOutput Input) : SV_Target
{
    float4 Color = FindOnTexture(Input.Place, Input.FirstCell).Sample(Constants.Texture) * GetTint();
    if (Constants.Light != 0)
    {
        Color.rgb = LightUp(Color.rgb, Textures[Constants.Light].SampleLevel(Input.Screen.xy / Input.Screen.z, 0.0).rgb);
    }
    return Color;
}

// The same behind fog
[shader("fragment")]
float4 FragmentInFog(FTileOutput Input) : SV_Target
{
    float4 Color = FindOnTexture(Input.Place, Input.FirstCell).Sample(Constants.Texture) * GetTint();
    const float4 Light = Textures[Constants.Light].SampleLevel(Input.Screen.xy / Input.Screen.z, 0.0);
    Color.rgb = ShowInFog(Color.rgb, Light, Constants.FogColor, Constants.Fog, Constants.FogLooks);
    return Color;
}

// Draws only the tint for opaque texels
[shader("fragment")]
float4 FragmentLayers(FTileOutput Input) : SV_Target
{
    const float4 Tint = GetTint();
    return float4(Tint.rgb, Tint.a * FindOnTexture(Input.Place, Input.FirstCell).Sample(Constants.Texture).a);
}

// How far the surface tilts to the right and down on the picture, and in the last value how much of it covers what is behind
float4 GetBump(FTileOutput Input)
{
    const FTexturePlace Found = FindOnTexture(Input.Place, Input.FirstCell);
    const float Coverage = Found.Sample(Constants.Texture).a * GetTint().a;
    const bool bFlat = Found.bEmpty || Constants.NormalMap == 0;
    return float4(bFlat ? float2(0.0) : GetTilt(Found.Sample(Constants.NormalMap).rg, Found.AcrossX, Found.AcrossY), 0.0, Coverage);
}

// The tilt, over that of what is behind it
[shader("fragment")]
float4 FragmentBumps(FTileOutput Input) : SV_Target
{
    return GetBump(Input);
}

// The way the surface faces in the colors of a normal map
[shader("fragment")]
float4 FragmentNormals(FTileOutput Input) : SV_Target
{
    const float4 Bump = GetBump(Input);
    return float4(ShowTilt(Bump.xy), Bump.w);
}
