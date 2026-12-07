// Shadow maps: the depth of each shadow caster as the sun sees it, into one cascade of the map.
// Depth is reversed: 1 nearest the sun. Cut-out casters read their base color's alpha and leave
// holes where the lit scene cuts them out

import Common;
import Instance;

struct FShadowConstants
{
    // Eye-relative world space to the cascade's clip space, by column
    float4 ViewProjection[4];

    // The eye, relative to the world's origin
    float3 Eye;
    uint Unused;

    FPrimitive* Primitives;
    FSection* Sections;

    // The sections each draw shows, after culling
    uint* Visible;

    // Every mesh's materials, by slot
    FMaterial* Materials;
};

[[vk::push_constant]]
ConstantBuffer<FShadowConstants> Constants;

// Every loaded texture, by its index, repeated past its edges
[[vk::binding(1, 0)]]
Sampler2D WrappedTextures[];

// A cut-out caster's point, as its fragment stage reads it
struct FMaskedOutput
{
    // Where it lies in the cascade's clip space
    float4 Position : SV_Position;

    // The texture coordinate, already moved onto the instance's cell
    float2 TextureCoordinate : TEXCOORD0;

    // The section drawn
    nointerpolation uint Section : SECTION;
};

// Point in the cascade's clip space of Position on Section
float4 PlaceCaster(FSection Section, float3 Position)
{
    const float3 World = PlacePoint(Constants.Primitives[Section.Primitive], Constants.Eye, Position);
    float4 Clip = Transform(Constants.ViewProjection, float4(World, 1.0));

    // Casters between the sun and the cascade's box are flattened onto its sun side, so they still cast
    Clip.z = min(Clip.z, Clip.w);
    return Clip;
}

[shader("vertex")]
float4 VertexMain(float3 Position : POSITION, uint Slot : SV_VulkanInstanceID) : SV_Position
{
    return PlaceCaster(Constants.Sections[Constants.Visible[Slot]], Position);
}

[shader("vertex")]
FMaskedOutput MaskedVertexMain(FVertexInput Input, uint Slot : SV_VulkanInstanceID)
{
    const uint Index = Constants.Visible[Slot];
    const FSection Section = Constants.Sections[Index];
    FMaskedOutput Output;
    Output.Position = PlaceCaster(Section, Input.Position);
    const FMaterial Material = Constants.Materials[Section.Material];
    const uint Cell = Constants.Primitives[Section.Primitive].Cell;
    Output.TextureCoordinate = CellCoordinate(Input.TextureCoordinate, Material, Cell);
    Output.Section = Index;
    return Output;
}

// Depth only: points whose alpha falls below the material's cutoff are left out of the map
[shader("fragment")]
void MaskedFragmentMain(FMaskedOutput Input)
{
    const FMaterial Material = Constants.Materials[Constants.Sections[Input.Section].Material];
    const float Alpha = WrappedTextures[NonUniformResourceIndex(Material.BaseColorTexture)]
                            .Sample(Input.TextureCoordinate)
                            .a;
    if (IsCutOut(Material, Alpha))
    {
        discard;
    }
}
