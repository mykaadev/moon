// The shaders of graphs that show nothing. Nothing runs them: their code changes whenever something changes that the shaders of
// graphs are made of, so it tells those of this engine from older ones

import GraphGlass;
import GraphHoles;
import GraphPixels;
import HolePoint;
import MaterialGraph;
import MeshPoint;
import ShownSurface;

[shader("compute")]
[numthreads(GraphGroupSize, 1, 1)]
void ShadeMain(uint3 Thread : SV_DispatchThreadID)
{
    FGraphPixel Pixel;
    if (FindGraphPixel(Thread.xy, Pixel))
    {
        FGraphSurface Look = {};
        LightGraphPixel(Pixel, Look);
    }
}

[shader("fragment")]
uint2 HolesMain(FHolePoint Input, uint Triangle : SV_PrimitiveID, bool bFrontFace : SV_IsFrontFace) : SV_Target
{
    CutHole(FindHole(Input, bFrontFace).Point.Distance);
    return PackPixel(Input.Slot, Triangle);
}

[shader("fragment")]
void HoleShadowMain(FHolePoint Input)
{
    CutHole(FindShadowHole(Input).Point.Distance);
}

[shader("fragment")]
FGlassPixel GlassMain(FVertexOutput Input, bool bFrontFace : SV_IsFrontFace)
{
    FGraphSurface Look = {};
    return LightGlass(FindGlass(Input, bFrontFace), Look, 0.5);
}
