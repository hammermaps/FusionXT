using System.Numerics;
using Avalonia;
using PxFoliage;
using PxMapTools;

string? gameDir = null, render = null, file = "scripts/foliage.json", profile = null, model = null;
float patch = 1024;
for (int i = 0; i < args.Length; i++)
{
	string Value() => ++i < args.Length ? args[i] : throw new ArgumentException($"{args[i - 1]} needs a value");
	switch (args[i])
	{
		case "--game": gameDir = Value(); break;
		case "--render": render = Value(); break;
		case "--file": file = Value(); break;
		case "--profile": profile = Value(); break;
		case "--model": model = Value(); break;
		case "--patch": patch = float.Parse(Value()); break;
		default:
			Console.WriteLine("pxfoliage [--game <dir>] [--render <png> [--file <name>] [--profile <name> | --model <name>] [--patch <units>]]");
			return args[i] is "--help" or "-h" ? 0 : 2;
	}
}

gameDir ??= FindGameDir();
if (gameDir == null)
{
	Console.Error.WriteLine("no game folder with scripts/foliage.json found, use --game <dir>");
	return 1;
}
gameDir = Path.GetFullPath(gameDir);

if (render == null)
{
	App.GameDir = gameDir;
	return AppBuilder.Configure<App>().UsePlatformDetect().StartWithClassicDesktopLifetime([]);
}

var library = new Library(gameDir);
var source = library.Files.FirstOrDefault(f => f.Name == file);
if (source == null)
{
	Console.Error.WriteLine($"no file {file}");
	return 1;
}
var instances = new List<Instance>();
var camera = Preview.Overview(patch);
var problems = new List<string>();
if (model != null)
{
	var loaded = library.Model($"models/foliage/{model}.mdl");
	if (loaded == null)
		return 1;
	instances.Add(new Instance(loaded, Vector3.Zero, 0, 1));
	camera = Preview.Single(loaded);
}
else instances = PlantScatter.Square(library, library.Resolve(source, profile ?? (source.Use.Length > 0 ? source.Use : "meadow"), problems), patch);
foreach (string problem in problems)
	Console.Error.WriteLine(problem);

var renderer = new Renderer();
renderer.Water = model == null && library.Resolve(source, profile ?? (source.Use.Length > 0 ? source.Use : "meadow")) is { Count: > 0 } all && all.All(p => p.Floating);
var watch = System.Diagnostics.Stopwatch.StartNew();
renderer.Render(1280, 720, camera, instances, model != null ? MathF.Max(64, camera.Distance) : patch);
Console.WriteLine($"{instances.Count} plants, {instances.Sum(p => p.Model.Triangles)} triangles, {watch.ElapsedMilliseconds} ms");
var rgb = new byte[1280 * 720 * 3];
for (int i = 0; i < 1280 * 720; i++)
{
	uint c = renderer.Pixels[i];
	rgb[i * 3] = (byte)(c >> 16);
	rgb[i * 3 + 1] = (byte)(c >> 8);
	rgb[i * 3 + 2] = (byte)c;
}
Png.Write(render, 1280, 720, 3, 8, rgb);
return problems.Count > 0 ? 1 : 0;

static string? FindGameDir()
{
	foreach (string start in new[] { AppContext.BaseDirectory, Directory.GetCurrentDirectory() })
	{
		for (var folder = new DirectoryInfo(start); folder != null; folder = folder.Parent)
		{
			foreach (string candidate in new[] { folder.FullName, Path.Combine(folder.FullName, "fusionxt"), Path.Combine(folder.FullName, "game_dir") })
			{
				if (File.Exists(Path.Combine(candidate, "scripts/foliage.json")))
					return candidate;
			}
		}
	}
	return null;
}
