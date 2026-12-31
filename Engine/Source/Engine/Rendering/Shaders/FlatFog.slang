// The fog of a 2D scene over its sprites and tiles
module FlatFog;

import Common;
import Tonemappers;

// The bits of Looks, as FFlatFogLook says
public static const uint GlowsBit = 1;
public static const uint UnlitBit = 2;

// Display values of Color in the light and the fog of its place. Light is the picture of the light there, and in its last value how thick the
// fog is at this height. Thickness is how much fog lies before it where the fog is thickest, and FogColor the color that it has
public float3 ShowInFog(float3 Color, float4 Light, float3 FogColor, float Thickness, uint Looks)
{
    const float Through = exp(-Thickness * Light.a);
    const float3 Lit = DisplayToLinear(Color) * ((Looks & UnlitBit) != 0 ? float3(1.0) : Light.rgb);
    const float3 Fog = FogColor * ((Looks & GlowsBit) != 0 ? Light.rgb : float3(1.0));
    return ShowLight(lerp(Fog, Lit, Through));
}
