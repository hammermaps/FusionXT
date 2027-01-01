using Avalonia;
using Avalonia.Controls.ApplicationLifetimes;
using Avalonia.Themes.Fluent;
using PxVoice;

string? root = null;
bool check = false, setup = false;
for (int i = 0; i < args.Length; i++)
{
	if (args[i] == "--root" && i + 1 < args.Length)
		root = args[++i];
	else if (args[i] == "--check")
		check = true;
	else if (args[i] == "--setup")
		setup = true;
	else
	{
		Console.WriteLine("pxvoice [--root <project folder>] [--check] [--setup]");
		return args[i] is "--help" or "-h" ? 0 : 2;
	}
}

root ??= Backend.FindRoot();
if (root == null)
{
	Console.Error.WriteLine("no project folder with mod/fusionxt found, use --root <folder>");
	return 1;
}
var runtime = new Runtime(Path.GetFullPath(root));

if (setup)
{
	await runtime.Setup(Console.WriteLine);
	return 0;
}
if (check)
{
	Console.WriteLine($"runtime {(runtime.IsReady ? "ready" : "not set up")} in {runtime.Home}");
	using var backend = new Backend(runtime);
	foreach (var voice in backend.Voices())
		Console.WriteLine($"{(voice.Available ? "ok     " : "missing")} {voice.Id,-10} {voice.Name}");
	return 0;
}

App.Start = () => new MainWindow(runtime);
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
