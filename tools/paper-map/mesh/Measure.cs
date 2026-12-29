using System.Text.Json;
using System.Text.Json.Nodes;
using NiflySharp;
using NiflySharp.Blocks;

static class Measure
{
    // The paper layers of a paper map mesh (every shape that is not the game's land or water), as JSON.
    public static JsonObject Run(string path)
    {
        var nif = new NifFile();
        if (nif.Load(path) != 0) throw new Exception("cannot load " + path);
        var shapes = new JsonArray();
        foreach (var shape in nif.GetShapes())
        {
            if (shape is not NiTriShape tri) continue;  // the game's land and water are BSTriShapes or textured LOD shapes
            var data = nif.GetBlock<NiTriShapeData>(tri.DataRef);
            var shader = nif.GetBlock<BSLightingShaderProperty>(tri.ShaderPropertyRef);
            var alpha = nif.GetBlock<NiAlphaProperty>(tri.AlphaPropertyRef);
            var set = shader == null ? null : nif.GetBlock<BSShaderTextureSet>(shader.TextureSetRef);
            if (shader?.ShaderType_SK_FO4 != NiflySharp.Enums.BSLightingShaderType.Default) continue;
            var verts = new JsonArray();
            for (int i = 0; i < data.Vertices.Count; i++)
            {
                var v = data.Vertices[i];
                var o = new JsonObject { ["x"] = v.X, ["y"] = v.Y };
                if (data.Vertices.Count <= 8 && data.UVSets?.Count > i) { o["u"] = data.UVSets[i].U; o["v"] = data.UVSets[i].V; }
                if (data.Vertices.Count <= 8) verts.Add(o);
            }
            shapes.Add(new JsonObject
            {
                ["name"] = tri.Name.String,
                ["x"] = tri.Translation.X, ["y"] = tri.Translation.Y, ["z"] = tri.Translation.Z,
                ["scale"] = tri.Scale,
                ["vertexCount"] = data.Vertices.Count,
                ["minX"] = data.Vertices.Min(v => v.X), ["maxX"] = data.Vertices.Max(v => v.X),
                ["minY"] = data.Vertices.Min(v => v.Y), ["maxY"] = data.Vertices.Max(v => v.Y),
                ["vertices"] = verts,
                ["triangles"] = new JsonArray(data.Triangles.Take(4).Select(t => (JsonNode)new JsonArray(t.V1, t.V2, t.V3)).ToArray()),
                ["texture"] = set?.Textures.FirstOrDefault()?.Content ?? "",
                ["flags1"] = (uint)shader.ShaderFlags_SSPF1, ["flags2"] = (uint)shader.ShaderFlags_SSPF2,
                ["emissive"] = new JsonArray(shader.EmissiveColor.R, shader.EmissiveColor.G, shader.EmissiveColor.B),
                ["emissiveMultiple"] = shader.EmissiveMultiple,
                ["alphaFlags"] = alpha == null ? null : alpha.Flags.Value, ["alphaThreshold"] = alpha?.Threshold,
            });
        }
        return new JsonObject { ["mesh"] = path, ["shapes"] = shapes };
    }
}
