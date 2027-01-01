using System.Numerics;
using Avalonia;
using Avalonia.Controls.ApplicationLifetimes;
using Avalonia.Themes.Fluent;
using PxFoliage;
using PxLandscape;
using PxMapTools;

string? gameDir = null, input = null, template = null, render = null;
bool export = false, compile = false;
int seed = 1;
for (int i = 0; i < args.Length; i++)
{
	string Value() => ++i < args.Length ? args[i] : throw new ArgumentException($"{args[i - 1]} needs a value");
	switch (args[i])
	{
		case "--game": gameDir = Value(); break;
		case "--template": template = Value(); break;
		case "--seed": seed = int.Parse(Value()); break;
		case "--export": export = true; break;
		case "--compile": export = compile = true; break;
		case "--render": render = Value(); break;
		default:
			if (!args[i].StartsWith('-'))
			{
				input = args[i];
				break;
			}
			Console.WriteLine("pxlandscape [project.json] [--game <dir>] [--template <name> [--seed <n>]] [--export] [--compile] [--render <png>]");
			Console.WriteLine("templates: " + string.Join(", ", Templates.Names));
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

try
{
	if (template != null && !Templates.Names.Contains(template))
		throw new InvalidDataException("no template \"" + template + "\": " + string.Join(", ", Templates.Names));
	var project = input != null ? Project.Load(input) : Templates.Make(template ?? "meadow hills", seed);
	project.Terrain.Validate();

	if (!export && render == null)
	{
		App.Start = () => new MainWindow(gameDir, project, input);
		return AppBuilder.Configure<App>().UsePlatformDetect().StartWithClassicDesktopLifetime([]);
	}

	if (export)
	{
		string path = Export.Map(project, gameDir, out int brushes);
		Console.WriteLine($"{path}: {brushes} brushes");
		if (compile)
		{
			string compilers = Compiler.FindCompilers(gameDir) ?? throw new InvalidDataException("no map compilers found");
			if (!await Compiler.Compile(compilers, path, Console.WriteLine))
				return 1;
		}
	}
	if (render != null)
	{
		Assets.WriteTextures(gameDir);
		var ground = new Ground(project, gameDir);
		var library = new Library(gameDir);
		var scene = new List<Instance> { new(new Looks(Assets.OpenWads(gameDir)).Model(ground, project), Vector3.Zero, 0, 1) };
		var watch = System.Diagnostics.Stopwatch.StartNew();
		scene.AddRange(ground.Plants(library, project, 12000, out int total));
		var renderer = new Renderer { FogStart = 4000, FogRange = 16000 };
		renderer.Render(1280, 800, new Camera { Target = Vector3.Zero, Yaw = MathF.PI / 2, Pitch = 0.6f, Distance = project.Terrain.Size[0] * 0.95f }, scene, 0);
		Console.WriteLine($"heights {ground.Low:0} to {ground.High:0}, {total} plants, {watch.ElapsedMilliseconds} ms");
		var rgb = new byte[1280 * 800 * 3];
		for (int i = 0; i < 1280 * 800; i++)
		{
			uint c = renderer.Pixels[i];
			(rgb[i * 3], rgb[i * 3 + 1], rgb[i * 3 + 2]) = ((byte)(c >> 16), (byte)(c >> 8), (byte)c);
		}
		Png.Write(render, 1280, 800, 3, 8, rgb);
	}
	return 0;
}
catch (Exception e) when (e is IOException or InvalidDataException or System.Text.Json.JsonException)
{
	Console.Error.WriteLine(e.Message);
	return 1;
}

static string? FindGameDir()
{
	foreach (string start in new[] { AppContext.BaseDirectory, Directory.GetCurrentDirectory() })
		for (var folder = new DirectoryInfo(start); folder != null; folder = folder.Parent)
			foreach (string candidate in new[] { folder.FullName, Path.Combine(folder.FullName, "fusionxt"), Path.Combine(folder.FullName, "game_dir") })
				if (File.Exists(Path.Combine(candidate, "scripts/foliage.json")))
					return candidate;
	return null;
}

sealed class App : Application
{
	public static Func<Avalonia.Controls.Window>? Start;

	public override void Initialize()
	{
		Styles.Add(new FluentTheme());
		RequestedThemeVariant = Avalonia.Styling.ThemeVariant.Dark;
	}

	public override void OnFrameworkInitializationCompleted()
	{
		if (ApplicationLifetime is IClassicDesktopStyleApplicationLifetime desktop && Start != null)
			desktop.MainWindow = Start();
		base.OnFrameworkInitializationCompleted();
	}
}
