// What the shaders of material graphs that cut holes are made of. The holes are cut while the triangles are drawn, once for the
// picture and once for the shadows
module GraphHoles;

import Common;
import HolePoint;
import Instance;
import MaterialGraph;
import MeshSurface;
import ShadowDraw;

// A point that may lie in a hole: what the graph looks at, and the numbers and images of its material
public struct FGraphHole
{
    public FGraphPoint Point;
    public float4* Numbers;
};

// What a graph looks at in the point Input, whose surface faces along Normal, when the world has run Time seconds and the scene
// has Values
FGraphPoint GetPoint(FHolePoint Input, float3 Normal, float3 Eye, float Time, FSceneValue* Values)
{
    FGraphPoint At;
    At.Texture = Input.TextureCoordinate;
    At.TextureAcrossX = ddx(Input.TextureCoordinate);
    At.TextureAcrossY = ddy(Input.TextureCoordinate);
    At.World = Eye + Input.RestPosition;
    At.WorldAcrossX = ddx(Input.RestPosition);
    At.WorldAcrossY = ddy(Input.RestPosition);
    At.Normal = normalize(Normal);
    At.Distance = length(Input.RestPosition);
    At.ToEye = -Input.RestPosition / max(At.Distance, 1e-4);
    At.Time = Time;
    At.Values = Values;
    return At;
}

// The point Input as the picture shows it
public FGraphHole FindHole(FHolePoint Input, bool bFrontFace)
{
    FGraphHole Hole;
    Hole.Point = GetPoint(Input, bFrontFace ? Input.Normal : -Input.Normal, Draw.Eye, Draw.Scene.Time, Draw.Scene.Values);
    Hole.Numbers = GetNumbers(Draw.Materials, Draw.Sections[Input.Section]);
    return Hole;
}

// The same for a shadow. The eye is still the camera's, so that the shadow has the holes that the camera sees
public FGraphHole FindShadowHole(FHolePoint Input)
{
    FGraphHole Hole;
    Hole.Point = GetPoint(Input, Input.Normal, ShadowDraw.Eye, ShadowDraw.Time, ShadowDraw.Values);
    Hole.Numbers = GetNumbers(ShadowDraw.Materials, ShadowDraw.Sections[Input.Section]);
    return Hole;
}

// Drops the point that is drawn when less than half of it is there
public void CutHole(float Cover)
{
    if (Cover < 0.5)
    {
        discard;
    }
}
