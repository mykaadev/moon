// The picture of the Milky Way, worked out once: a bright band with a wide warm middle, clouds of stars and dark lanes of
// dust. A row holds all longitudes of the galaxy, its middle at the center, and the columns go from its north pole to its
// south pole

import Common;
import Noise;

// One triangle that covers the image drawn into
[shader("vertex")]
FScreenOutput VertexMain(uint Vertex : SV_VertexID)
{
    return ScreenTriangle(Vertex);
}

[shader("fragment")]
float4 FragmentMain(FScreenOutput Input) : SV_Target
{
    const float Longitude = (Input.TextureCoordinate.x - 0.5) * 2.0 * Pi;
    const float Latitude = (0.5 - Input.TextureCoordinate.y) * Pi;
    const float3 Direction = float3(cos(Latitude) * cos(Longitude), cos(Latitude) * sin(Longitude), sin(Latitude));

    // The band, wider and brighter toward the middle of the galaxy, its edge frayed
    const float Middle = exp(-Longitude * Longitude / 0.35);
    const float Near = exp(-Longitude * Longitude / 2.6);
    const float Frayed = Latitude + (Layers(Direction * 5.0, 7) - 0.5) * 0.16;
    const float Width = lerp(0.085, 0.19, Middle);
    const float Band = exp(-Frayed * Frayed / (2.0 * Width * Width));
    const float Clumps = lerp(0.45, 1.35, smoothstep(0.3, 0.72, Layers(Direction * 11.0 + 31.0, 7)));
    float Light = Band * Clumps * (0.24 + 0.5 * Near + 0.55 * Middle);

    // The dust: one long lane near the middle of the band, with branches
    const float Bend = Latitude - 0.015 + (Layers(Direction * 4.0 + 57.0, 7) - 0.5) * 0.20;
    const float Lane = exp(-Bend * Bend / 0.0016) * smoothstep(0.28, 0.58, Layers(Direction * 7.0 + 83.0, 6));
    const float Branches = smoothstep(0.52, 0.74, Layers(Direction * 15.0 + 5.0, 6)) * Band;
    const float Dust = saturate(Lane * 0.95 + Branches * 0.6) * saturate(0.25 + Near);
    Light *= 1.0 - 0.85 * Dust;

    // The grain of stars too dim to see one by one
    const float Grain = Scatter(int3(floor(Direction * 420.0)));
    Light *= 0.9 + 0.7 * Grain * Grain * Grain * Grain * Grain;

    const float3 Cool = float3(0.74, 0.85, 1.10);
    const float3 Warm = float3(1.15, 0.94, 0.72);
    const float3 Red = float3(1.15, 0.80, 0.62);
    const float3 Color = lerp(lerp(Cool, Warm, saturate(Middle * 0.9 + 0.2 * Near)), Red, 0.6 * Dust);
    return float4(Color * Light, 1.0);
}
