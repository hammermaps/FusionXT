using Avalonia;
using Avalonia.Controls;
using Avalonia.Layout;
using Avalonia.Media;

namespace PxLauncher;

public sealed class MainWindow : Window
{
	// the colours of the main menu of the game
	static readonly IBrush Back = new SolidColorBrush(Color.Parse("#08080E"));
	static readonly IBrush Box = new SolidColorBrush(Color.Parse("#14141C"));
	static readonly IBrush Orange = new SolidColorBrush(Color.Parse("#FF8A24"));
	static readonly IBrush Frame = new SolidColorBrush(Color.Parse("#70FF8A24"));
	static readonly IBrush Light = new SolidColorBrush(Color.Parse("#FFD696"));
	static readonly IBrush White = new SolidColorBrush(Color.Parse("#EBEBEB"));
	const string Menu = "(main menu)";

	readonly TextBlock status = new() { Foreground = Light, TextWrapping = TextWrapping.Wrap };
	readonly string root;

	public MainWindow(string root, ProgramList list)
	{
		this.root = root;
		Title = "FusionXT";
		Width = 640;
		SizeToContent = SizeToContent.Height;
		Background = Back;

		var page = new StackPanel { Margin = new Thickness(20), Spacing = 14 };
		page.Children.Add(new TextBlock { Text = "FusionXT", FontSize = 34, FontWeight = FontWeight.Bold, Foreground = Orange });
		page.Children.Add(GamePanel(list.Game));
		foreach (var group in list.Groups)
		{
			var rows = new StackPanel { Spacing = 8 };
			foreach (var program in group.Programs)
				rows.Children.Add(Row(program));
			page.Children.Add(Section(group.Title, rows));
		}
		page.Children.Add(status);
		Content = page;
	}

	Control GamePanel(Game game)
	{
		var maps = new ComboBox { Width = 260 };
		maps.Items.Add(Menu);
		foreach (string map in Launching.Maps(root, game.Maps))
			maps.Items.Add(map);
		maps.SelectedIndex = 0;
		var window = new CheckBox { Content = "In a window", IsChecked = true, Foreground = White };
		var coop = new CheckBox { Content = "Cooperative server", Foreground = White };
		var developer = new CheckBox { Content = "Developer mode", Foreground = White };

		var file = Launching.Resolve(root, game.Path);
		var play = Action("Play", file != null);
		play.Click += (_, _) =>
		{
			string? map = maps.SelectedItem as string;
			map = map == Menu ? null : map;
			if (coop.IsChecked == true && map == null)
			{
				status.Text = "A cooperative server needs a map.";
				return;
			}
			Run(file!, Launching.GameArguments(game, map, window.IsChecked == true, coop.IsChecked == true, developer.IsChecked == true), true, "game");
		};

		var options = new StackPanel { Spacing = 6 };
		options.Children.Add(new StackPanel
		{
			Orientation = Orientation.Horizontal,
			Spacing = 12,
			Children = { new TextBlock { Text = "Map", Foreground = White, VerticalAlignment = VerticalAlignment.Center }, maps, play }
		});
		options.Children.Add(new StackPanel { Orientation = Orientation.Horizontal, Spacing = 16, Children = { window, coop, developer } });
		return Section("Game", options);
	}

	Control Row(Program_ program)
	{
		var file = Launching.Resolve(root, program.Path);
		var start = Action(program.Name, file != null);
		start.Width = 160;
		start.Click += (_, _) => Run(file!, program.Arguments ?? [], false, program.Name);
		var text = new TextBlock
		{
			Text = file != null ? program.Description : program.Description + " (not installed)",
			Foreground = file != null ? White : Brushes.Gray,
			VerticalAlignment = VerticalAlignment.Center,
			TextWrapping = TextWrapping.Wrap
		};
		var row = new DockPanel();
		DockPanel.SetDock(start, Dock.Left);
		start.Margin = new Thickness(0, 0, 14, 0);
		row.Children.Add(start);
		row.Children.Add(text);
		return row;
	}

	void Run(string file, IEnumerable<string> arguments, bool game, string name)
	{
		try
		{
			Launching.Start(root, file, arguments, game);
			status.Text = "Started " + name + ".";
		}
		catch (Exception e) when (e is System.ComponentModel.Win32Exception or IOException or UnauthorizedAccessException)
		{
			status.Text = name + " could not be started: " + e.Message;
		}
	}

	static Button Action(string text, bool enabled) => new()
	{
		Content = text,
		IsEnabled = enabled,
		MinWidth = 100,
		HorizontalContentAlignment = HorizontalAlignment.Center,
		Foreground = enabled ? Light : Brushes.Gray,
		Background = Back,
		BorderBrush = enabled ? Orange : Frame,
		BorderThickness = new Thickness(1.5),
		CornerRadius = new CornerRadius(6)
	};

	static Control Section(string title, Control content) => new Border
	{
		Background = Box,
		BorderBrush = Frame,
		BorderThickness = new Thickness(1),
		CornerRadius = new CornerRadius(8),
		Padding = new Thickness(14),
		Child = new StackPanel
		{
			Spacing = 10,
			Children = { new TextBlock { Text = title.ToUpperInvariant(), Foreground = Orange, FontWeight = FontWeight.Bold }, content }
		}
	};
}
