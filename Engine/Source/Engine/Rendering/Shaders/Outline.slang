// The outline over the scene: a line just outside the outlined meshes' mask edge

import Common;

struct FOutlineConstants
{
    // The line's color, in display values
    float4 Color;

    // One pixel of the mask, as a share of its size
    float2 Texel;

    // The mask
    uint Mask;

    // Pixels per point of the display, which widens the line
    float Scale;
};

[[vk::push_constant]]
ConstantBuffer<FOutlineConstants> Constants;

// The full outline's width and the faint one's, in points
static const float SelectedWidth = 2.0;
static const float HoveredWidth = 1.5;

// How strong the line is where the scene covers the mesh, and how strong the faint outline is
static const float CoveredStrength = 0.35;
static const float HoveredStrength = 0.5;

// One triangle that covers the scene's part of the target
[shader("vertex")]
FScreenOutput VertexMain(uint Vertex : SV_VertexID)
{
    return ScreenTriangle(Vertex);
}

// Strength of a line through a pixel Distance from a mesh pixel, for a line Width wide
float LineStrength(float Distance, float Width, float Seen)
{
    return saturate(Width + 1.0 - Distance) * lerp(CoveredStrength, 1.0, Seen);
}

// The strongest outline line that a mask pixel in reach draws at this pixel
[shader("fragment")]
float4 FragmentMain(FScreenOutput Input) : SV_Target
{
    const uint Mask = Constants.Mask;
    const float4 Center = Textures[Mask].SampleLevel(Input.TextureCoordinate, 0.0);
    const float Selected = SelectedWidth * Constants.Scale;
    const float Hovered = HoveredWidth * Constants.Scale;
    const int Reach = int(ceil(max(Selected, Hovered)));
    float2 Strength = float2(0.0);
    for (int Y = -Reach; Y <= Reach; ++Y)
    {
        for (int X = -Reach; X <= Reach; ++X)
        {
            const float2 Offset = float2(X, Y);
            const float4 Near = Textures[Mask].SampleLevel(Input.TextureCoordinate + Offset * Constants.Texel, 0.0);
            const float Distance = length(Offset);
            if (Near.r > 0.5)
            {
                Strength.x = max(Strength.x, LineStrength(Distance, Selected, Near.g));
            }
            if (Near.b > 0.5)
            {
                Strength.y = max(Strength.y, LineStrength(Distance, Hovered, Near.a));
            }
        }
    }
    Strength *= float2(Center.r > 0.5 ? 0.0 : 1.0, Center.b > 0.5 ? 0.0 : HoveredStrength);
    const float Alpha = max(Strength.x, Strength.y) * Constants.Color.a;
    return float4(Constants.Color.rgb * Alpha, Alpha);
}
