// The post processes' last picture, drawn over the target as the tonemap would have been

import PostProcess;

[[vk::push_constant]]
ConstantBuffer<FPostProcessInput> Constants;

// One triangle that covers the viewport
[shader("vertex")]
FScreenOutput VertexMain(uint Vertex : SV_VertexID)
{
    return ScreenTriangle(Vertex);
}

// Premultiplied already: the target keeps (1 - alpha) and the color is added
[shader("fragment")]
float4 FragmentMain(FScreenOutput Input) : SV_Target
{
    return ReadPicture(Constants, Input.TextureCoordinate);
}
