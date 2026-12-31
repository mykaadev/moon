// How much detail each kind of placed mesh needs in a view. Whoever tests or draws meshes asks here, and knows no kind itself
module DetailRules;

import Instance;

// What one kind gets in one view, in pixels of it: for the shadow map, a pixel is a texel
public struct FDetailRule
{
    // How far it may stray from its full mesh, and the least radius that it is still drawn with
    public float Error;
    public float LeastSize;

    // How far it moves before its shadow is drawn again, and 1 when that waits for its turn after what the GPU moved
    public float Motion;
    public uint TakesTurns;
};

// The rule in Rules, those of a view, for Primitive
public FDetailRule GetDetailRule(FDetailRule* Rules, FPrimitive Primitive)
{
    return Rules[(Primitive.Flags >> InstanceRulesShift) & 0xFF];
}
