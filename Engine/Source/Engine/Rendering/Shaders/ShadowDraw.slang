// What the shaders that draw casters into the sun's shadow map are told
module ShadowDraw;

import Common;
import Instance;
import ShadowPages;
import Wind;

public struct FShadowConstants
{
    // The eye, relative to the world's origin, and the seconds that the world has run
    public float3 Eye;
    public float Time;

    public FPrimitive* Primitives;
    public FSection* Sections;

    // Which caster goes into which tile, by instance
    public FShadowInstance* Instances;

    // Every mesh's materials, by slot
    public FMaterial* Materials;
    public FShadowPages* Pages;

    // The wind; null when nothing sways
    public FWind* Wind;

    // The scene values that materials read, by their places
    public FSceneValue* Values;
};

[[vk::push_constant]]
public ConstantBuffer<FShadowConstants> ShadowDraw;
