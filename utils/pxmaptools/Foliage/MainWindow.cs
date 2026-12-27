using System.Globalization;
using System.Numerics;
using System.Text.Json.Nodes;
using Avalonia;
using Avalonia.Controls;
using Avalonia.Layout;
using Avalonia.Media;
using Avalonia.Media.Imaging;
using Avalonia.Platform.Storage;

namespace PxFoliage;

public sealed class MainWindow : Window
{
	Library library = null!;
	ProfileFile file = null!;
	string profile = "";
	string? single;	// a model which is shown alone
	bool filling;	// controls are set by the program

	readonly ComboBox files = new() { MinWidth = 260 };
	readonly TextBox newName = new() { Width = 170, PlaceholderText = "name" };
	readonly ListBox profiles = new();
	readonly ListBox variants = new();
	readonly CheckBox use = new() { Content = "preset uses this profile" };
	readonly ComboBox patch = new() { ItemsSource = new[] { 512, 1024, 2048, 4096 }, SelectedIndex = 1 };
	readonly Slider factor = new() { Minimum = 0.1, Maximum = 2, Value = 1, Width = 160 };
	readonly TextBlock info = new() { VerticalAlignment = VerticalAlignment.Center };
	readonly TextBlock status = new() { TextWrapping = TextWrapping.Wrap, Margin = new Thickness(8, 4) };
	readonly StackPanel entries = new() { Spacing = 8 };
	readonly Preview preview = new();
	readonly Dictionary<string, Bitmap?> thumbnails = [];
	bool discard;

	public MainWindow(string gameDir)
	{
		Width = 1500;
		Height = 900;
		Content = Build();
		preview.Report = text => info.Text = text;
		Open(gameDir);
		Closing += async (_, e) =>
		{
			if (discard || !library.Files.Any(f => f.Changed))
				return;
			e.Cancel = true;
			if (await Ask("Save the changes before closing?", "Save", "Discard") is { } save)
			{
				if (save)
					SaveAll();
				discard = true;
				Close();
			}
		};
	}

	static Button Command(string text, Action action)
	{
		var button = new Button { Content = text };
		button.Click += (_, _) => action();
		return button;
	}

	static StackPanel Row(params Control[] controls)
	{
		var panel = new StackPanel { Orientation = Orientation.Horizontal, Spacing = 6 };
		panel.Children.AddRange(controls);
		return panel;
	}

	static TextBlock Label(string text) => new() { Text = text, VerticalAlignment = VerticalAlignment.Center };

	static TextBlock Heading(string text) => new() { Text = text, FontWeight = FontWeight.Bold, Margin = new Thickness(0, 4) };

	Control Build()
	{
		files.SelectionChanged += (_, _) =>
		{
			if (!filling && files.SelectedIndex >= 0)
				SelectFile(library.Files[files.SelectedIndex]);
		};
		profiles.SelectionChanged += (_, _) =>
		{
			if (filling || profiles.SelectedItem is not ListBoxItem { Tag: string name })
				return;
			single = null;
			variants.SelectedIndex = -1;
			SelectProfile(name);
		};
		variants.SelectionChanged += (_, _) =>
		{
			if (filling || variants.SelectedItem is not ListBoxItem { Tag: string model })
				return;
			single = model;
			Refresh(true);
		};
		use.IsCheckedChanged += (_, _) =>
		{
			if (filling)
				return;
			file.Use = use.IsChecked == true ? profile : "";
			Changed();
		};
		patch.SelectionChanged += (_, _) => { if (!filling) Refresh(true); };
		factor.ValueChanged += (_, _) => { if (!filling) Refresh(false); };

		var top = Row(Label("File"), files, Command("Save", SaveAll), Command("Reload", () => Open(library.GameDir)),
			Command("Game folder…", ChooseFolder), Label("   New preset"), newName, Command("Create", NewPreset));
		top.Margin = new Thickness(8);

		var left = new Grid { RowDefinitions = new RowDefinitions("Auto,2*,Auto,Auto,3*,Auto"), Width = 270, Margin = new Thickness(8, 0) };
		var buttons = Row(Command("New", () => NewProfile(false)), Command("Copy", () => NewProfile(true)), Command("Delete", DeleteProfile));
		var add = Command("Add to profile", AddSelected);
		add.HorizontalAlignment = HorizontalAlignment.Stretch;
		Control[] parts = [Heading("Profiles"), profiles, new StackPanel { Spacing = 4, Children = { buttons, use } }, Heading("Plants (click to view one)"), variants, add];
		for (int i = 0; i < parts.Length; i++)
		{
			Grid.SetRow(parts[i], i);
			left.Children.Add(parts[i]);
		}

		var bar = Row(Label("Area"), patch, Label("units   Density"), factor, Command("Reset view", () => Refresh(true)), info);
		bar.Margin = new Thickness(0, 0, 0, 6);
		var center = new DockPanel();
		DockPanel.SetDock(bar, Dock.Top);
		center.Children.Add(bar);
		center.Children.Add(preview);

		var right = new ScrollViewer { Width = 390, Content = entries, Padding = new Thickness(8, 0, 16, 0) };

		var all = new DockPanel();
		DockPanel.SetDock(top, Dock.Top);
		DockPanel.SetDock(status, Dock.Bottom);
		DockPanel.SetDock(left, Dock.Left);
		DockPanel.SetDock(right, Dock.Right);
		all.Children.AddRange([top, status, left, right, center]);
		return all;
	}

	void Open(string gameDir)
	{
		string? wanted = file?.Name;
		try { library = new Library(gameDir); }
		catch (Exception e) when (e is IOException or System.Text.Json.JsonException or InvalidOperationException)
		{
			status.Text = $"cannot read the profiles: {e.Message}";
			if (library == null)
				throw;
			return;
		}
		thumbnails.Clear();
		filling = true;
		files.ItemsSource = library.Files.Select(f => f.Name).ToList();
		int index = Math.Max(0, library.Files.FindIndex(f => f.Name == wanted));
		files.SelectedIndex = index;
		variants.ItemsSource = library.Models.Select(Variant).ToList();
		filling = false;
		Title = $"pxfoliage – {library.GameDir}";
		SelectFile(library.Files[index]);
		status.Text = $"{library.Models.Count} plants, {library.Files.Count} files. Changes are shown at once and written with Save.";
	}

	ListBoxItem Variant(string model)
	{
		var loaded = library.Model(model);
		var text = loaded == null ? "can't be read" : $"{loaded.Height:0} units high, {loaded.Triangles} triangles";
		return new ListBoxItem
		{
			Tag = model,
			Content = Row(new Image { Width = 52, Height = 52, Source = Thumbnail(model) }, new StackPanel
			{
				VerticalAlignment = VerticalAlignment.Center,
				Children = { Label(Short(model)), new TextBlock { Text = text, FontSize = 11, Opacity = 0.6 } }
			})
		};
	}

	static string Short(string model) => Path.GetFileNameWithoutExtension(model);

	Bitmap? Thumbnail(string model)
	{
		if (thumbnails.TryGetValue(model, out var bitmap))
			return bitmap;
		if (library.Model(model) is { } loaded)
		{
			var renderer = new Renderer();
			var camera = Preview.Single(loaded);
			camera.Distance *= 0.82f;
			renderer.Render(104, 104, camera, [new Instance(loaded, Vector3.Zero, 0.4f, 1)], 0);
			bitmap = Preview.ToBitmap(renderer.Pixels, 104, 104);
		}
		thumbnails[model] = bitmap;
		return bitmap;
	}

	void SelectFile(ProfileFile selected)
	{
		file = selected;
		single = null;
		FillProfiles(file.Use.Length > 0 ? file.Use : file.Profiles.Select(p => p.Key).FirstOrDefault()
			?? file.Textures.Select(t => t.Value?["profile"]?.GetValue<string>()).FirstOrDefault() ?? "meadow");
		Refresh(true);
	}

	/// <summary>Fills the list and selects a profile, the ones of other files are grey.</summary>
	void FillProfiles(string wanted)
	{
		var visible = library.Visible(file);
		if (!visible.ContainsKey(wanted))
			wanted = visible.Keys.FirstOrDefault() ?? "";
		var items = visible.Keys.Select(name => new ListBoxItem
		{
			Tag = name,
			Content = name == file.Use ? name + "  (used)" : name,
			Opacity = file.Profiles.ContainsKey(name) ? 1 : 0.55
		}).ToList();
		filling = true;
		profiles.ItemsSource = items;
		profiles.SelectedItem = items.FirstOrDefault(i => (string)i.Tag! == wanted);
		use.IsVisible = file.IsPreset;
		use.IsChecked = file.Use == wanted;
		filling = false;
		profile = wanted;
		FillEntries();
	}

	void SelectProfile(string name)
	{
		profile = name;
		filling = true;
		use.IsChecked = file.Use == name;
		filling = false;
		FillEntries();
		Refresh(false);
	}

	void Changed()
	{
		file.Changed = true;
		status.Text = $"{file.Name} has unsaved changes.";
		Refresh(false);
	}

	void Refresh(bool resetView)
	{
		if (single != null && library.Model(single) is { } model)
		{
			var camera = Preview.Single(model);
			preview.Show([new Instance(model, Vector3.Zero, 0, 1)], MathF.Max(64, camera.Distance), camera);
			return;
		}
		int size = patch.SelectedItem is int value ? value : 1024;
		var problems = new List<string>();
		var plants = library.Resolve(file, profile, problems);
		if (problems.Count > 0)
			status.Text = string.Join(", ", problems.Distinct());
		preview.Renderer.Water = plants.Count > 0 && plants.All(p => p.Floating);
		preview.Show(PlantScatter.Square(library, plants, size, (float)factor.Value), size, resetView ? Preview.Overview(size) : null);
	}

	NumericUpDown Number(JsonObject entry, string key, float value, float step, float min, float max)
	{
		var box = new NumericUpDown
		{
			Value = (decimal)Library.Number(entry, key, value), Increment = (decimal)step, Minimum = (decimal)min, Maximum = (decimal)max,
			Width = 150, FormatString = "0.##", NumberFormat = CultureInfo.InvariantCulture.NumberFormat
		};
		box.ValueChanged += (_, _) =>
		{
			if (box.Value is not { } wanted)
				return;
			if (key is "seed" or "groups")
				entry[key] = (int)wanted;
			else entry[key] = (double)Math.Round(wanted, 3);
			Changed();
		};
		return box;
	}

	CheckBox Floating(JsonObject entry)
	{
		var box = new CheckBox { IsChecked = entry["floating"] is JsonValue v && v.TryGetValue(out bool on) && on };
		box.IsCheckedChanged += (_, _) =>
		{
			if (box.IsChecked == true)
				entry["floating"] = true;
			else entry.Remove("floating");
			Changed();
		};
		return box;
	}

	static Control Field(string name, Control box, string help)
	{
		var label = new TextBlock { Text = name, Width = 70, VerticalAlignment = VerticalAlignment.Center };
		ToolTip.SetTip(label, help);
		return Row(label, box);
	}

	void FillEntries()
	{
		entries.Children.Clear();
		bool own = file.Profiles[profile] is JsonArray;
		var list = library.Visible(file).GetValueOrDefault(profile);
		if (list == null)
			return;
		entries.Children.Add(Heading($"Profile \"{profile}\""));
		if (!own)
		{
			entries.Children.Add(new TextBlock { Text = "It comes from scripts/foliage.json. Copy it into this file to change it here; the copy replaces it.", TextWrapping = TextWrapping.Wrap });
			entries.Children.Add(Command("Copy into " + file.Name, () =>
			{
				file.Profiles[profile] = list.DeepClone();
				file.Changed = true;
				FillProfiles(profile);
			}));
		}

		foreach (var entry in list.OfType<JsonObject>().ToList())
		{
			var panel = new StackPanel { Spacing = 4, IsEnabled = own };
			var remove = Command("Remove", () =>
			{
				list.Remove(entry);
				FillEntries();
				Changed();
			});
			if (entry["include"]?.GetValue<string>() is { } include)
			{
				panel.Children.Add(Row(Heading($"all of \"{include}\""), remove));
				panel.Children.Add(Field("factor", Number(entry, "factor", 1, 0.1f, 0, 100), "multiplies the density of the included plants"));
			}
			else if (entry["model"]?.GetValue<string>() is { } model)
			{
				float min = Library.Number(entry, "minScale", 1);
				panel.Children.Add(Row(new Image { Width = 40, Height = 40, Source = Thumbnail(model) }, Heading(Short(model)), remove));
				panel.Children.Add(Field("density", Number(entry, "density", 1, 5, 0, 100000), "plants per 1024 x 1024 units"));
				panel.Children.Add(Field("min size", Number(entry, "minScale", 1, 0.05f, 0.01f, 16), "smallest scale"));
				panel.Children.Add(Field("max size", Number(entry, "maxScale", min, 0.05f, 0.01f, 16), "largest scale"));
				panel.Children.Add(Field("groups", Number(entry, "groups", 0, 50, 0, 8192), "size of the groups in units, 0 spreads evenly"));
				panel.Children.Add(Field("seed", Number(entry, "seed", 1, 1, 0, 100000), "another number, another arrangement"));
				panel.Children.Add(Field("on water", Floating(entry), "lies on water and drifts with it"));
			}
			entries.Children.Add(new Border { BorderBrush = Brushes.Gray, BorderThickness = new Thickness(1), CornerRadius = new CornerRadius(4), Padding = new Thickness(8), Child = panel });
		}

		if (own)
		{
			var others = new ComboBox { ItemsSource = library.Visible(file).Keys.Where(k => k != profile).ToList(), Width = 180, PlaceholderText = "another profile" };
			entries.Children.Add(Row(others, Command("Include", () =>
			{
				if (others.SelectedItem is not string name)
					return;
				list.Add(new JsonObject { ["include"] = name, ["factor"] = 1.0 });
				FillEntries();
				Changed();
			})));
		}
		FillTextures();
	}

	/// <summary>Which textures of a map get which profile.</summary>
	void FillTextures()
	{
		entries.Children.Add(Heading($"Textures in {file.Name}"));
		var names = library.Visible(file).Keys.Append("none").ToList();
		foreach (var (texture, value) in file.Textures.ToList())
		{
			if (value is not JsonObject entry)
				continue;
			var choice = new ComboBox { ItemsSource = names, SelectedItem = entry["profile"]?.GetValue<string>(), Width = 170 };
			choice.SelectionChanged += (_, _) =>
			{
				if (choice.SelectedItem is not string name)
					return;
				entry["profile"] = name;
				Changed();
			};
			entries.Children.Add(new StackPanel
			{
				Spacing = 4,
				Children =
				{
					Row(Label(texture), choice, Command("Remove", () => { file.Textures.Remove(texture); FillEntries(); Changed(); })),
					Field("factor", Number(entry, "factor", 1, 0.1f, 0, 100), "multiplies the density on this texture")
				}
			});
		}
		var added = new TextBox { Width = 170, PlaceholderText = "texture name" };
		entries.Children.Add(Row(added, Command("Assign", () =>
		{
			string name = added.Text?.Trim() ?? "";
			if (name.Length == 0 || profile.Length == 0)
				return;
			file.Textures[name] = new JsonObject { ["profile"] = profile };
			FillEntries();
			Changed();
		})));
	}

	void AddSelected()
	{
		if (variants.SelectedItem is not ListBoxItem { Tag: string model })
			status.Text = "Choose a plant first.";
		else if (file.Profiles[profile] is not JsonArray list)
			status.Text = "Copy the profile into this file first.";
		else
		{
			// a start which shows the plant without hiding the others: flowers, bushes, trees
			float height = library.Model(model)?.Height ?? 0;
			int density = height < 45 ? 80 : height < 130 ? 8 : 3;
			list.Add(new JsonObject { ["model"] = model, ["density"] = density, ["minScale"] = 0.8, ["maxScale"] = 1.2, ["seed"] = list.Count + 200 });
			single = null;
			variants.SelectedIndex = -1;
			FillEntries();
			Changed();
		}
	}

	void NewProfile(bool copy)
	{
		string stem = copy && profile.Length > 0 ? profile + "_copy" : "profile", name = stem;
		var visible = library.Visible(file);
		for (int i = 2; visible.ContainsKey(name); i++)
			name = $"{stem}{i}";
		file.Profiles[name] = copy && visible.TryGetValue(profile, out var source) ? source.DeepClone() : new JsonArray();
		file.Changed = true;
		single = null;
		FillProfiles(name);
		Refresh(false);
	}

	void DeleteProfile()
	{
		if (!file.Profiles.Remove(profile))
		{
			status.Text = "This profile belongs to another file.";
			return;
		}
		if (file.Use == profile)
			file.Use = "";
		file.Changed = true;
		FillProfiles(profile);
		Refresh(false);
	}

	void NewPreset()
	{
		string name = (newName.Text ?? "").Trim().ToLowerInvariant();
		if (name.Length == 0 || name.Any(c => !char.IsAsciiLetterOrDigit(c) && c != '_' && c != '-'))
		{
			status.Text = "A preset name consists of letters, digits, _ and -.";
			return;
		}
		string path = $"scripts/foliage/{name}.json";
		if (library.Files.Any(f => f.Name == path))
		{
			status.Text = $"{path} exists already.";
			return;
		}
		var created = ProfileFile.Load(library.GameDir, path);
		created.Header = $"// preset \"{name}\", load it with \"r_foliage_preset {name}\"\n";
		created.Profiles[name] = library.Visible(file).TryGetValue(profile, out var source) ? source.DeepClone() : new JsonArray();
		created.Use = name;
		library.Files.Add(created);
		filling = true;
		files.ItemsSource = library.Files.Select(f => f.Name).ToList();
		files.SelectedIndex = library.Files.Count - 1;
		filling = false;
		SelectFile(created);
		status.Text = $"{path} is written with Save; the game needs a restart of the map to know it.";
	}

	void SaveAll()
	{
		var written = new List<string>();
		try
		{
			foreach (var changed in library.Files.Where(f => f.Changed))
			{
				changed.Save();
				written.Add(changed.Name);
			}
		}
		catch (Exception e) when (e is IOException or UnauthorizedAccessException)
		{
			status.Text = $"cannot save: {e.Message}";
			return;
		}
		status.Text = written.Count > 0 ? $"saved {string.Join(", ", written)}; in the game: r_foliage_reload" : "nothing to save";
	}

	async void ChooseFolder()
	{
		var folders = await StorageProvider.OpenFolderPickerAsync(new FolderPickerOpenOptions { Title = "Game folder with scripts/foliage.json" });
		if (folders.Count == 0 || folders[0].TryGetLocalPath() is not { } path)
			return;
		if (!File.Exists(Path.Combine(path, "scripts/foliage.json")))
			status.Text = $"{path} has no scripts/foliage.json.";
		else if (!library.Files.Any(f => f.Changed) || await Ask("Drop the unsaved changes?", "Drop", "Keep") == true)
			Open(path);
	}

	/// <summary>null: cancelled.</summary>
	async Task<bool?> Ask(string question, string yes, string no)
	{
		var dialog = new Window { Title = "pxfoliage", SizeToContent = SizeToContent.WidthAndHeight, WindowStartupLocation = WindowStartupLocation.CenterOwner };
		var buttons = Row(Command(yes, () => dialog.Close(true)), Command(no, () => dialog.Close(false)), Command("Cancel", () => dialog.Close(null)));
		dialog.Content = new StackPanel { Margin = new Thickness(20), Spacing = 12, Children = { Label(question), buttons } };
		return await dialog.ShowDialog<bool?>(this);
	}
}
