// How the bumps of 2D pictures tilt on the screen, for sprites and tiles
module Bumps;

// How far a surface tilts to the right and down on the picture. Bump is the red and green of its normal map. AcrossX and AcrossY are
// how far the place on the texture goes for one pixel to the right and one down
public float2 GetTilt(float2 Bump, float2 AcrossX, float2 AcrossY)
{
    const float Facing = AcrossX.x * AcrossY.y - AcrossX.y * AcrossY.x;
    if (Facing == 0.0)
    {
        return float2(0.0);
    }

    // The ways that the right and the bottom of the texture show on the picture, so what is turned or mirrored tilts as it shows
    const float2 Right = normalize(float2(AcrossY.y, -AcrossX.y) * sign(Facing));
    const float2 Down = normalize(float2(-AcrossY.x, AcrossX.x) * sign(Facing));
    Bump = Bump * 2.0 - 1.0;
    return Right * Bump.x - Down * Bump.y;
}

// The way that a surface with Tilt faces, in the colors of a normal map: red to the right, green up and blue to the front
public float3 ShowTilt(float2 Tilt)
{
    return float3(Tilt.x, -Tilt.y, sqrt(saturate(1.0 - dot(Tilt, Tilt)))) * 0.5 + 0.5;
}
