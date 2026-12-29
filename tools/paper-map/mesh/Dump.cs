using System.Collections;
using System.Reflection;
using NiflySharp;
using NiflySharp.Interfaces;

static class Dump
{
    // Every public property of every block, one level deep, for finding what a mesh sets.
    public static void Run(string path)
    {
        var nif = new NifFile();
        if (nif.Load(path) != 0) throw new Exception("cannot load " + path);
        Console.WriteLine($"== {path} ({nif.Header.Version})");
        for (int i = 0; i < nif.Blocks.Count; i++)
        {
            var b = nif.Blocks[i];
            Console.WriteLine($"[{i}] {b.GetType().Name}");
            foreach (var p in b.GetType().GetProperties(BindingFlags.Public | BindingFlags.Instance))
            {
                if (p.GetIndexParameters().Length > 0) continue;
                object v;
                try { v = p.GetValue(b); } catch { continue; }
                Console.WriteLine($"    {p.Name} = {Show(v)}");
            }
        }
    }

    static string Show(object v)
    {
        if (v == null) return "null";
        if (v is string s) return s;
        if (v is NiString ns) return "\"" + ns.Content + "\"";
        if (v is NiflySharp.NiStringRef sr) return "\"" + sr.String + "\"";
        if (v is INiRef r) return "#" + r.Index;
        if (v is IEnumerable e)
        {
            var items = e.Cast<object>().ToList();
            var shown = items.Take(8).Select(Show);
            return $"[{items.Count}] " + string.Join(", ", shown) + (items.Count > 8 ? " ..." : "");
        }
        var t = v.GetType();
        if (t.IsPrimitive || t.IsEnum) return v.ToString();
        var fields = t.GetProperties(BindingFlags.Public | BindingFlags.Instance).Where(p => p.GetIndexParameters().Length == 0).Take(12)
            .Select(p => { try { return p.Name + ":" + (p.GetValue(v) is var x && x != null && (x.GetType().IsPrimitive || x.GetType().IsEnum) ? x : x?.ToString()); } catch { return p.Name + ":?"; } });
        var fs = t.GetFields(BindingFlags.Public | BindingFlags.Instance).Take(12).Select(f => f.Name + ":" + f.GetValue(v));
        return "{" + string.Join(" ", fields.Concat(fs)) + "}";
    }
}
