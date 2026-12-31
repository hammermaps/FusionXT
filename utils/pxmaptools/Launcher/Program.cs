using Avalonia;
using Avalonia.Controls.ApplicationLifetimes;
using Avalonia.Themes.Fluent;
using PxLauncher;

string? root = null;
bool check = false;
for (int i = 0; i < args.Length; i++)
{
	if (args[i] == "--root" && i + 1 < args.Length)
		root = args[++i];
	else if (args[i] == "--check")
		check = true;
	else
	{
		Console.WriteLine("pxlauncher [--root <staged game folder>] [--check]");
		return args[i] is "--help" or "-h" ? 0 : 2;
	}
}

// the built-in list tells which file marks the folder of the game
var list = ProgramList.Load(AppContext.BaseDirectory);
root = Path.GetFullPath(root ?? Launching.FindRoot(list.Game.Path));
list = ProgramList.Load(root);

if (check)
{
	bool game = Launching.Resolve(root, list.Game.Path) != null;
	Console.WriteLine($"folder: {root}");
	Console.WriteLine($"{(game ? "ok     " : "missing")} game: {list.Game.Path} ({Launching.Maps(root, list.Game.Maps).Count} maps)");
	foreach (var program in list.Groups.SelectMany(g => g.Programs))
		Console.WriteLine($"{(Launching.Resolve(root, program.Path) != null ? "ok     " : "missing")} {program.Name}: {program.Path}");
	return game ? 0 : 1;
}

App.Start = () => new MainWindow(root, list);
return AppBuilder.Configure<App>().UsePlatformDetect().StartWithClassicDesktopLifetime([]);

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
