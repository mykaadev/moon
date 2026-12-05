// The colors of the views that show what the renderer does instead of the lit scene, shared by
// the debug entry points of the scene's shaders
module DebugViews;

// The lit scene: the debug entry points are not used
public static const uint DebugLit = 0;

// Each surface in its base color, without light
public static const uint DebugUnlit = 1;

// The light alone, on surfaces of middle gray
public static const uint DebugLighting = 2;

// The edges of the triangles, in one gray
public static const uint DebugWireframe = 3;

// What the debug entry points know of one pixel
public struct FDebugPixel
{
    // The surface's linear base color, texture and tint together
    public float3 BaseColor;
};

// The linear color of Pixel in the view Mode
public float3 DebugColor(uint Mode, FDebugPixel Pixel)
{
    switch (Mode)
    {
    case DebugUnlit:
        return Pixel.BaseColor;
    case DebugWireframe:
        return float3(0.323, 0.366, 0.451);
    default:
        return float3(1.0, 0.0, 1.0);
    }
}
