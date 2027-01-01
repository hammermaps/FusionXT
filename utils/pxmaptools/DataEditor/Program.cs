using Avalonia;
using Avalonia.Controls.ApplicationLifetimes;
using Avalonia.Themes.Fluent;
using PxData;

string? gameDir = null, open = null;
bool check = false;
for (int i = 0; i < args.Length; i++)
{
	if (args[i] == "--game" && i + 1 < args.Length)
		gameDir = args[++i];
	else if (args[i] == "--check")
		check = true;
	else if (!args[i].StartsWith('-'))
		open = args[i];
	else
	{
		Console.WriteLine("pxdata [--game <dir>] [--check] [<file, like sound/materials.json>]");
		return args[i] is "--help" or "-h" ? 0 : 2;
	}
}

gameDir ??= FindGameDir();
if (gameDir == null || !Directory.Exists(gameDir))
{
	Console.Error.WriteLine("no game folder found, use --game <dir>");
	return 1;
}
gameDir = Path.GetFullPath(gameDir);

if (!check)
{
	App.Start = () => new MainWindow(gameDir, open);
	return AppBuilder.Configure<App>().UsePlatformDetect().StartWithClassicDesktopLifetime([]);
}

int bad = 0;
var files = Catalog.Scan(gameDir).Where(f => f.Exists && (open == null || f.Name == open)).ToList();
foreach (var file in files)
{
	var errors = Catalog.Check(gameDir, file);
	bad += errors.Count > 0 ? 1 : 0;
	Console.WriteLine($"{(errors.Count == 0 ? "ok   " : "ERROR")} {file.Name}");
	foreach (string error in errors.Take(8))
		Console.WriteLine($"      {error}");
}
Console.WriteLine($"{files.Count} files, {bad} with errors");
return bad > 0 ? 1 : 0;

static string? FindGameDir()
{
	foreach (string start in new[] { AppContext.BaseDirectory, Directory.GetCurrentDirectory() })
		for (var folder = new DirectoryInfo(start); folder != null; folder = folder.Parent)
			foreach (string candidate in new[] { folder.FullName, Path.Combine(folder.FullName, "fusionxt"), Path.Combine(folder.FullName, "game_dir") })
				if (File.Exists(Path.Combine(candidate, "scripts/materials.def")))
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
