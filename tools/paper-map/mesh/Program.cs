using System.Text.Json;
using System.Text.Json.Nodes;

switch (args.FirstOrDefault())
{
    case "dump":
        foreach (var p in args.Skip(1)) Dump.Run(p);
        return 0;
    case "measure":
        var all = new JsonArray(args.Skip(1).Select(p => (JsonNode)Measure.Run(p)).ToArray());
        Console.WriteLine(all.ToJsonString(new JsonSerializerOptions { WriteIndented = true }));
        return 0;
    case "build":
        foreach (var p in args.Skip(1)) Build.Run(JsonNode.Parse(File.ReadAllText(p)).AsObject());
        return 0;
    default:
        Console.Error.WriteLine("usage: dump <mesh>... | measure <mesh>... | build <job.json>...");
        return 1;
}
