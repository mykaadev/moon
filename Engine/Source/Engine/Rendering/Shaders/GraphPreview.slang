// Small pictures of what the nodes of a graph give, one beside the other on a flat square
module GraphPreview;

import MaterialGraph;

// How large the square and the ball of a picture are, in centimeters
static const float PreviewSize = 100.0;

// The cell that At lies in, of Cells across and down
public uint GetPreviewCell(FGraphPoint At, uint2 Cells)
{
    const uint2 Cell = min(uint2(At.Texture * float2(Cells)), Cells - 1);
    return Cell.y * Cells.x + Cell.x;
}

// What a node looks at in the cell that At lies in: a square of the world that faces the eye, or a ball
public FGraphPoint GetPreviewPoint(FGraphPoint At, uint2 Cells, bool bBall)
{
    const float2 Scale = float2(Cells);
    FGraphPoint Inside = At;
    Inside.Texture = frac(At.Texture * Scale);
    Inside.TextureAcrossX = At.TextureAcrossX * Scale;
    Inside.TextureAcrossY = At.TextureAcrossY * Scale;
    const float2 Middle = (Inside.Texture - 0.5) * float2(1.0, -1.0);
    const float2 Way = Middle * 2.0;
    const float Toward = sqrt(saturate(1.0 - dot(Way, Way)));
    Inside.Normal = bBall ? normalize(float3(-Toward, Way.x, Way.y)) : float3(-1.0, 0.0, 0.0);
    Inside.World = bBall ? Inside.Normal * PreviewSize * 0.5 : float3(0.0, Middle.x, Middle.y) * PreviewSize;
    Inside.WorldAcrossX = float3(0.0, Inside.TextureAcrossX.x, -Inside.TextureAcrossX.y) * PreviewSize;
    Inside.WorldAcrossY = float3(0.0, Inside.TextureAcrossY.x, -Inside.TextureAcrossY.y) * PreviewSize;
    Inside.ToEye = float3(-1.0, 0.0, 0.0);
    Inside.Distance = PreviewSize * 3.0;
    return Inside;
}

// The surface that shows Value as it is, and nothing outside of a ball
public FGraphSurface ShowPreview(float3 Value, FGraphPoint At, uint2 Cells, bool bBall)
{
    const float2 Way = frac(At.Texture * float2(Cells)) * 2.0 - 1.0;
    FGraphSurface Look;
    Look.Color = bBall && dot(Way, Way) > 1.0 ? float3(0.02) : saturate(Value);
    Look.Metallic = 0.0;
    Look.Roughness = 1.0;
    Look.Occlusion = 1.0;
    Look.Normal = float3(0.0, 0.0, 1.0);
    Look.Glow = float3(0.0);
    return Look;
}
