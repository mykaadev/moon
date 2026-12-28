// The sun's shadow map: the depth of each caster as the sun sees it, with reversed depth. Casters are drawn into tiles
// of several pages, and the pages drawn this frame are then copied into the pool

import Common;
import HolePoint;
import Instance;
import ShadowDraw;
import ShadowPages;
import Wind;

// A caster's point in its tile
struct FCasterPoint
{
    float4 Position : SV_Position;

    // How far inside its tile's four edges it is; what lies outside is cut off
    float Edges[4] : SV_ClipDistance;
};

// A cut-out caster's point, as its fragment stage reads it
struct FMaskedOutput
{
    FCasterPoint Point;

    // The texture coordinate, already moved onto the instance's cell
    float2 TextureCoordinate : TEXCOORD0;

    // The section drawn
    nointerpolation uint Section : SECTION;
};

// Position on Section, in the tile of Block
FCasterPoint PlaceCaster(FSection Section, uint Block, float3 Position)
{
    FShadowPages* Pages = ShadowDraw.Pages;
    const uint Number = Block & 0xFFFFu;
    const uint Level = Number / ShadowBlocksPerLevel;
    const uint InLevel = Number % ShadowBlocksPerLevel;
    const int2 InSquare = int2(InLevel % ShadowBlocksAcross, InLevel / ShadowBlocksAcross) * ShadowBlockPages
                          - GetBlockShift(Pages, Level);
    const FPrimitive Primitive = ShadowDraw.Primitives[Section.Primitive];
    const float3 World = SwayPlace(ShadowDraw.Wind, Primitive, Section.Primitive, Section.Batch, ShadowDraw.Eye,
                                   PlacePoint(Primitive, ShadowDraw.Eye, Position));
    const float2 Inside = GetShadowPlace(Pages, Level, World) + float2(ShadowPagesAcross / 2 - InSquare);
    const float2 Texel = ShadowPageBorder + Inside * ShadowPageInside;

    // Casters nearer to the sun than the depth reaches are flattened onto its sun side
    FCasterPoint Point;
    Point.Position = float4((GetTileCorner(Block >> 16) + Texel) * Pages.TilesTexel * 2.0 - 1.0,
                            min(GetShadowDepth(Pages, dot(Pages.Along, World), 0), 1.0), 1.0);
    Point.Edges[0] = Texel.x;
    Point.Edges[1] = Texel.y;
    Point.Edges[2] = ShadowTileTexels - Texel.x;
    Point.Edges[3] = ShadowTileTexels - Texel.y;
    return Point;
}

[shader("vertex")]
FCasterPoint VertexMain(float3 Position : POSITION, uint Slot : SV_VulkanInstanceID)
{
    const FShadowInstance Drawn = ShadowDraw.Instances[Slot];
    return PlaceCaster(ShadowDraw.Sections[Drawn.Section], Drawn.Block, Position);
}

[shader("vertex")]
FMaskedOutput MaskedVertexMain(FVertexInput Input, uint Slot : SV_VulkanInstanceID)
{
    const FShadowInstance Drawn = ShadowDraw.Instances[Slot];
    const FSection Section = ShadowDraw.Sections[Drawn.Section];
    FMaskedOutput Output;
    Output.Point = PlaceCaster(Section, Drawn.Block, Input.Position);
    const FMaterial Material = ShadowDraw.Materials[Section.Material];
    const uint Cell = ShadowDraw.Primitives[Section.Primitive].Cell;
    Output.TextureCoordinate = CellCoordinate(Input.TextureCoordinate, Material, Cell);
    Output.Section = Drawn.Section;
    return Output;
}

// A caster whose material's graph cuts holes
struct FHoleCaster
{
    FCasterPoint Point;
    FHolePoint Hole;
};

[shader("vertex")]
FHoleCaster HoleVertexMain(FVertexInput Input, uint Slot : SV_VulkanInstanceID)
{
    const FShadowInstance Drawn = ShadowDraw.Instances[Slot];
    const FSection Section = ShadowDraw.Sections[Drawn.Section];
    FHoleCaster Output;
    Output.Point = PlaceCaster(Section, Drawn.Block, Input.Position);
    Output.Hole = MakeHolePoint(ShadowDraw.Primitives[Section.Primitive], ShadowDraw.Eye, Input, Drawn.Section, Slot);
    return Output;
}

// Depth only: points whose alpha falls below the material's cutoff are left out of the map
[shader("fragment")]
void MaskedFragmentMain(FMaskedOutput Input)
{
    const FMaterial Material = ShadowDraw.Materials[ShadowDraw.Sections[Input.Section].Material];
    const float Alpha = WrappedTextures[NonUniformResourceIndex(Material.BaseColorTexture)]
                            .Sample(Input.TextureCoordinate)
                            .a;
    if (IsCutOut(Material, Alpha))
    {
        discard;
    }
}

// A corner of a page that is copied out of its tile
struct FCopyOutput
{
    float4 Position : SV_Position;

    // From a texel of the pool to the one of the tiles
    nointerpolation float2 ToTile : TILE;
};

[shader("vertex")]
FCopyOutput CopyVertexMain(uint Vertex : SV_VertexID, uint Slot : SV_VulkanInstanceID)
{
    static const float2 Corners[6] = {float2(0, 0), float2(1, 0), float2(0, 1), float2(0, 1), float2(1, 0), float2(1, 1)};
    FShadowPages* Pages = ShadowDraw.Pages;
    const uint Index = Pages.Drawn[Slot];
    const FShadowPage Page = Pages.Pages[Index];
    FCopyOutput Output;
    if (Page.Owner == 0)
    {
        // A new page without a tile was given back
        Output.Position = float4(0.0, 0.0, 0.0, 1.0);
        Output.ToTile = float2(0.0);
        return Output;
    }
    const uint Level = (Page.Owner - 1) / ShadowPagesPerLevel;
    const int2 InSquare = Page.FromEye + ShadowPagesAcross / 2;
    const int2 InBlock = (InSquare + GetBlockShift(Pages, Level)) & (ShadowBlockPages - 1);
    const uint Tile = Pages.Blocks[GetShadowBlock(Pages, Level, InSquare)];
    const float2 Corner = GetPageCorner(Index);

    // A page whose block has no tile keeps what it held
    const float2 Across = Tile != 0 ? Corners[Vertex] * ShadowPageTexels : float2(0.0);
    Output.Position = float4((Corner + Across) * Pages.PoolTexel * 2.0 - 1.0, 0.0, 1.0);
    Output.ToTile = Tile != 0 ? GetTileCorner(Tile - 1) + float2(InBlock) * ShadowPageInside - Corner : float2(0.0);
    return Output;
}

[shader("fragment")]
float CopyFragmentMain(FCopyOutput Input) : SV_Depth
{
    const int2 Texel = int2(Input.Position.xy + Input.ToTile);
    return DepthMaps[NonUniformResourceIndex(ShadowDraw.Pages.Tiles)].Load(int3(Texel, 0));
}
