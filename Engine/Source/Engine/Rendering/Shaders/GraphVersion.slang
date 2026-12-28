// The shader of a graph that shows nothing. Nothing runs it: its code changes whenever something changes that the shaders of
// graphs are made of, so it tells those of this engine from older ones

import GraphPixels;
import MaterialGraph;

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
