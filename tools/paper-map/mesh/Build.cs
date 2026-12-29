using System.Numerics;
using System.Text.Json.Nodes;
using NiflySharp;
using NiflySharp.Blocks;
using NiflySharp.Enums;
using NiflySharp.Structs;

// Builds one LOD 32 chunk with paper layers, the way the paper map mods do (docs/design/05-paper-map.md):
// the game's own land and water for the chunk, plus flat squares far above it that the map camera looks
// down on. The job is JSON:
//   { "out": "...btr", "land": "...btr" or null,
//     "layers": [ { "name": "paper", "x": 0, "y": 0, "z": 180000, "half": 262000,
//                   "texture": "textures\\terrain\\tamriel\\paper.dds", "style": "paper" }, ... ] }
// x, y are the square's centre in the chunk's own units (the chunk's south-west corner is 0, 0); half is half
// its side. Styles, as measured in the installed packs:
//   paper  lit only by itself (Own_Emit, emissive 1 x 0.78), alpha-tested at 128 so a picture can have torn edges
//   plain  model-space normals, emissive 0.5 x 1, no alpha (the packs' back layer, and some packs' pictures)
//   blank  plain with no texture (FWMF's flat sheet under Tamriel's paper)
static class Build
{
    const uint ZBufferTest = 0x80000000, OwnEmit = 0x00400000, ModelSpaceNormals = 0x00001000;

    public static void Run(JsonObject job)
    {
        string landPath = (string)job["land"];
        var nif = new NifFile();
        if (landPath != null)
        {
            if (nif.Load(landPath) != 0) throw new Exception("cannot load " + landPath);
        }
        else
        {
            nif = new NifFile(NiVersion.GetSSE(), true);
        }
        var root = nif.GetRootNode() ?? throw new Exception("no root node");

        foreach (JsonObject layer in job["layers"].AsArray())
        {
            string name = (string)layer["name"], style = (string)layer["style"];
            float x = (float)layer["x"], y = (float)layer["y"], z = (float)layer["z"], half = (float)layer["half"];
            string texture = style == "blank" ? "" : (string)layer["texture"];
            bool paper = style == "paper";

            var corners = new List<Vector3> { new(half, half, 0), new(-half, half, 0), new(-half, -half, 0), new(half, -half, 0) };
            // North up: the picture's top edge is the square's +Y edge, its left edge the -X edge.
            var uvs = new List<TexCoord> { new() { U = 1, V = 0 }, new() { U = 0, V = 0 }, new() { U = 0, V = 1 }, new() { U = 1, V = 1 } };
            var triangles = new List<Triangle> { new(0, 1, 2), new(0, 2, 3) };
            // The paper's normals are zero, as in the packs: it takes no light from the weather, only its own.
            var normals = paper ? Enumerable.Repeat(Vector3.Zero, 4).ToList() : null;
            var data = new NiTriShapeData(corners, triangles, style == "blank" ? null : uvs, normals);
            if (paper)
            {
                // Zero tangents too, as in the packs: NiflySharp works them out from the UVs, and with them a
                // renderer can find the paper a normal and light it with the sun and the ambient, past its own glow.
                data.Tangents = Enumerable.Repeat(Vector3.Zero, 4).ToList();
                data.Bitangents = Enumerable.Repeat(Vector3.Zero, 4).ToList();
            }

            var set = new BSShaderTextureSet { NumTextures = 9, Textures = Enumerable.Range(0, 9).Select(i => new NiString4(i == 0 ? texture : "")).ToList() };
            var shader = new BSLightingShaderProperty
            {
                ShaderType_SK_FO4 = BSLightingShaderType.Default,
                ShaderFlags_SSPF1 = (SkyrimShaderPropertyFlags1)(paper ? ZBufferTest | OwnEmit : ZBufferTest | OwnEmit | ModelSpaceNormals),
                ShaderFlags_SSPF2 = SkyrimShaderPropertyFlags2.ZBuffer_Write,
                EmissiveColor = paper ? new Color4 { R = 1, G = 1, B = 1, A = 0 } : new Color4 { R = 0.5f, G = 0.5f, B = 0.5f, A = 0 },
                EmissiveMultiple = paper ? 0.78f : 1f,
                // Matte, as the packs' layers are. NiflySharp's defaults (glossiness 80, rim light 2, soft light
                // 0.3) made a polished sheet that Community Shaders' image-based light and GGX Fresnel lit as a
                // white glare over the whole map; ENB had hidden it.
                Glossiness = 1f,
                RimlightPower = 0f,
                Softlight = 0f,
            };

            var shape = new NiTriShape
            {
                Name = new NiStringRef(name),
                Flags_ui = 14,
                Translation = new Vector3(x, y, z),
                Scale = 1,
            };
            shape.DataRef = new NiBlockRef<NiGeometryData>(nif.AddBlock(data));
            shape.GeometryData = data;
            shader.TextureSetRef = new NiBlockRef<BSShaderTextureSet>(nif.AddBlock(set));
            shape.ShaderPropertyRef = new NiBlockRef<BSShaderProperty>(nif.AddBlock(shader));
            if (paper)
            {
                var alpha = new NiAlphaProperty { Threshold = 128 };
                alpha.Flags = new NiflySharp.Bitfields.AlphaFlags { Value = 4844 };
                shape.AlphaPropertyRef = new NiBlockRef<NiAlphaProperty>(nif.AddBlock(alpha));
            }
            int id = nif.AddBlock(shape);
            foreach (var s in shape.StringRefs) s.Index = nif.Header.AddOrFindStringId(s.String);
            root.Children.AddBlockRef(id);
            root.NumChildren = (uint)root.Children.Count;
            shape.UpdateBounds();
        }

        // The chunk's bounding box grown to hold the layers too, as FWMF's Tamriel mesh does. The root culls with
        // CULL_ALLPASS, so this is a precaution, not what makes the paper show.
        if (root is BSMultiBoundNode bound && nif.GetBlock<BSMultiBound>(bound.MultiBound) is { } multi
            && nif.GetBlock<BSMultiBoundAABB>(multi.Data) is { } box)
        {
            Vector3 min = box.Position - box.Extent, max = box.Position + box.Extent;
            foreach (JsonObject layer in job["layers"].AsArray())
            {
                float x = (float)layer["x"], y = (float)layer["y"], z = (float)layer["z"], half = (float)layer["half"];
                min = Vector3.Min(min, new Vector3(x - half, y - half, z));
                max = Vector3.Max(max, new Vector3(x + half, y + half, z));
            }
            box.Position = (min + max) / 2;
            box.Extent = (max - min) / 2;
        }

        string outPath = (string)job["out"];
        Directory.CreateDirectory(Path.GetDirectoryName(outPath));
        if (nif.Save(outPath) != 0) throw new Exception("cannot save " + outPath);
    }
}
