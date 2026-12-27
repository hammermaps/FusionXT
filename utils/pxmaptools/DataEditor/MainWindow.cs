using System.Text.Json.Nodes;
using Avalonia;
using Avalonia.Controls;
using Avalonia.Controls.Templates;
using Avalonia.Input;
using Avalonia.Media;
using Avalonia.Threading;

namespace PxData;

public sealed class MainWindow : Window
{
	readonly string gameDir;
	readonly ListBox list = new() { Width = 330 };
	readonly TextBlock purpose = new() { Margin = new Thickness(8, 6), TextWrapping = TextWrapping.Wrap };
	readonly TextBlock problems = new() { Margin = new Thickness(8, 6), TextWrapping = TextWrapping.Wrap };
	readonly TabControl tabs = new();
	readonly TabItem form = new() { Header = "form" };
	readonly TabItem raw = new() { Header = "text" };
	readonly TextBox source = new() { AcceptsReturn = true, AcceptsTab = true, FontFamily = new FontFamily("monospace") };
	readonly Button save = new() { Content = "save (Ctrl+S)", Margin = new Thickness(4) };
	readonly Button reload = new() { Content = "discard changes", Margin = new Thickness(4) };
	readonly DispatcherTimer timer = new() { Interval = TimeSpan.FromMilliseconds(300) };

	DataFile? file;
	JsonNode? tree;
	string text = "";	// as it is on disk
	bool changed, filling, treeNewer;

	public MainWindow(string gameDir, string? open)
	{
		this.gameDir = gameDir;
		Width = 1500;
		Height = 900;

		list.ItemTemplate = new FuncDataTemplate<DataFile>((f, _) =>
		{
			var panel = new StackPanel { Margin = new Thickness(0, 2) };
			if (f == null)
				return panel;
			panel.Children.Add(new TextBlock { Text = f.Exists ? f.Name : $"{f.Name}  (new)", Opacity = f.Exists ? 1 : 0.55 });
			panel.Children.Add(new TextBlock { Text = f.Kind.Purpose, FontSize = 11, Opacity = 0.6, TextWrapping = TextWrapping.Wrap, MaxWidth = 290 });
			return panel;
		});
		list.SelectionChanged += (_, _) =>
		{
			if (filling || list.SelectedItem is not DataFile chosen || chosen == file)
				return;
			if (changed)
			{
				problems.Text = "save or discard the changes first";
				filling = true;
				list.SelectedItem = file;
				filling = false;
				return;
			}
			Load(chosen);
		};

		var buttons = new StackPanel { Orientation = Avalonia.Layout.Orientation.Horizontal };
		buttons.Children.Add(save);
		buttons.Children.Add(reload);
		save.Click += (_, _) => Save();
		reload.Click += (_, _) =>
		{
			if (file != null)
				Load(file);
		};

		tabs.ItemsSource = new[] { form, raw };
		raw.Content = source;
		tabs.SelectionChanged += (_, e) =>
		{
			if (e.Source == tabs)
				SwitchTab();
		};
		source.TextChanged += (_, _) =>
		{
			if (!filling && source.Text != Current())
			{
				treeNewer = false;
				text = source.Text ?? "";
				MarkChanged();
			}
		};
		timer.Tick += (_, _) => Check();

		var right = new DockPanel();
		DockPanel.SetDock(purpose, Dock.Top);
		DockPanel.SetDock(buttons, Dock.Bottom);
		DockPanel.SetDock(problems, Dock.Bottom);
		right.Children.Add(purpose);
		right.Children.Add(buttons);
		right.Children.Add(new ScrollViewer { Content = problems, MaxHeight = 140 });
		DockPanel.SetDock(right.Children[^1], Dock.Bottom);
		right.Children.Add(tabs);

		var all = new DockPanel();
		DockPanel.SetDock(list, Dock.Left);
		all.Children.Add(list);
		all.Children.Add(right);
		Content = all;

		KeyDown += (_, e) =>
		{
			if (e.Key == Key.S && e.KeyModifiers == KeyModifiers.Control)
			{
				Save();
				e.Handled = true;
			}
		};
		Closing += (_, e) =>
		{
			// closing twice throws the changes away
			if (changed && problems.Text?.StartsWith("there are unsaved") != true)
			{
				problems.Text = "there are unsaved changes: save, or close again to discard them";
				e.Cancel = true;
			}
		};

		FillList();
		var files = (List<DataFile>)list.ItemsSource!;
		list.SelectedItem = files.FirstOrDefault(f => f.Name == open) ?? files.FirstOrDefault(f => f.Name == Catalog.TextureList) ?? files.FirstOrDefault();
	}

	void FillList()
	{
		filling = true;
		var files = Catalog.Scan(gameDir);
		list.ItemsSource = files;
		list.SelectedItem = files.FirstOrDefault(f => f.Name == file?.Name);
		filling = false;
	}

	void Load(DataFile chosen)
	{
		file = chosen;
		string path = Path.Combine(gameDir, chosen.Name);
		text = File.Exists(path) ? File.ReadAllText(path) : chosen.Kind.Empty + "\n";
		changed = treeNewer = false;
		purpose.Text = $"{chosen.Name} — {chosen.Kind.Purpose}" + (JsonFile.HasInnerComments(text) ? "   (has comments between the entries: only the text tab keeps them)" : "");
		filling = true;
		source.Text = text;
		filling = false;
		BuildForm();
		tabs.SelectedItem = tree == null ? raw : form;
		Title = $"pxdata – {chosen.Name} – {gameDir}";
		Check();
	}

	void BuildForm()
	{
		form.Content = null;
		tree = null;
		try
		{
			tree = JsonFile.Parse(text);
			form.Content = file!.Kind.Pattern == Catalog.TextureList && tree is JsonObject root
				? new MaterialsView(gameDir, root, TreeChanged)
				: new FormView(gameDir, tree, file.Kind.Rules(), TreeChanged);
		}
		catch (Exception e) when (e is InvalidDataException or IOException)
		{
			form.Content = new TextBlock { Text = $"correct the text first: {e.Message}", Margin = new Thickness(8), TextWrapping = TextWrapping.Wrap };
		}
	}

	/// <summary>The content as it would be saved.</summary>
	string Current() => treeNewer && tree != null ? JsonFile.Write(tree, text) : text;

	void TreeChanged()
	{
		treeNewer = true;
		MarkChanged();
	}

	void MarkChanged()
	{
		changed = true;
		Title = $"pxdata – {file!.Name} * – {gameDir}";
		timer.Stop();
		timer.Start();
	}

	void SwitchTab()
	{
		if (file == null)
			return;
		if (tabs.SelectedItem == raw && treeNewer)
		{
			text = Current();
			treeNewer = false;
			filling = true;
			source.Text = text;
			filling = false;
		}
		else if (tabs.SelectedItem == form && !treeNewer && changed)
			BuildForm();
	}

	void Check()
	{
		timer.Stop();
		if (file == null)
			return;
		var errors = new List<string>();
		try
		{
			file.Kind.Rules().Validate(JsonFile.Parse(Current()), "", errors);
		}
		catch (InvalidDataException e)
		{
			errors.Add(e.Message);
		}
		problems.Text = errors.Count == 0 ? "✓ the game takes this file" : string.Join("\n", errors.Take(30));
		problems.Foreground = errors.Count == 0 ? Brushes.LightGreen : Brushes.Orange;
	}

	void Save()
	{
		if (file == null || !changed)
			return;
		try
		{
			string content = Current();
			JsonFile.Parse(content);
			JsonFile.Save(Path.Combine(gameDir, file.Name), content);
			text = content;
			treeNewer = changed = false;
			Title = $"pxdata – {file.Name} – {gameDir}";
			if (!file.Exists)
			{
				file = file with { Exists = true };
				FillList();
			}
			Check();
			problems.Text += "   saved";
		}
		catch (Exception e) when (e is InvalidDataException or IOException or UnauthorizedAccessException)
		{
			problems.Text = $"not saved: {e.Message}";
			problems.Foreground = Brushes.Orange;
		}
	}
}
