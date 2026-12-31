// What the shaders of material graphs that are glass are made of. Glass is lit as it is drawn, over what lies behind it
module GraphGlass;

import MaterialGraph;
import MeshPoint;
import MeshSurface;
import SeeThrough;

// A point of glass: where it is, what the graph looks at there, and the numbers and images of its material
public struct FGraphGlass
{
    public FSurfacePoint Place;
    public FSurfaceChange Change;
    public bool bFrontFace;
    public FGraphPoint Point;
    public float4* Numbers;
};

public FGraphGlass FindGlass(FVertexOutput Input, bool bFrontFace)
{
    FGraphGlass Glass;
    Glass.Place = GetPoint(Input);
    Glass.Change = GetChange(Input);
    KeepBehindWater(Input.Position);
    Glass.bFrontFace = bFrontFace;
    Glass.Point = GetGraphPoint(Glass.Place, Glass.Change, bFrontFace);
    Glass.Numbers = GetNumbers(Draw.Materials, Draw.Sections[Glass.Place.Section]);
    return Glass;
}

// What a pixel gets from Glass, of which its graph says Look and that it hides Cover of what lies behind it
public FGlassPixel LightGlass(FGraphGlass Glass, FGraphSurface Look, float Cover)
{
    return PackGlass(LitGlass(Glass.Place, MakeGraphSurface(Look, Glass.Place, Glass.Change, Glass.bFrontFace), Cover));
}
