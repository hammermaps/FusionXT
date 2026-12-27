using System.Globalization;
using System.Numerics;
using Avalonia;
using Avalonia.Controls;
using Avalonia.Input;
using Avalonia.Layout;
using Avalonia.Media;
using Avalonia.Platform.Storage;
using Avalonia.Threading;
using PxFoliage;
using PxMapTools;

namespace PxLandscape;

public sealed class MainWindow : Window
{
	static readonly string[] Tools = ["select", "start", "mountain", "range", "volcano", "crater", "mesa", "canyon", "path", "flatten"];
	static readonly string[] Global = ["noise", "ridges", "peaks", "border", "terrace", "smooth", "erosion", "heightmap"];

	readonly string gameDir;
	readonly Library library;
	Looks looks;
	readonly List<string> textures;
	Project project;
	string? file;
	readonly Stack<Project> undo = new();
	Ground? ground;

	readonly TopView top = new();
	readonly Preview view = new();
	readonly TextBlock status = new() { Margin = new Thickness(8, 4) };
	readonly StackPanel panel = new() { Margin = new Thickness(8), Spacing = 6 };
	readonly ListBox features = new() { Height = 190 };
	readonly StackPanel values = new() { Spacing = 4 };
	readonly CheckBox plants = new() { Content = "plants in the preview", IsChecked = true };
	readonly DispatcherTimer timer = new() { Interval = TimeSpan.FromMilliseconds(120) };
	bool building, pending, filling, framed;

	public MainWindow(string gameDir, Project start, string? path)
	{
		this.gameDir = gameDir;
		project = start;
		file = path;
		library = new Library(gameDir);
		Assets.WriteTextures(gameDir);
		var wads = Assets.OpenWads(gameDir);
		looks = new Looks(wads);
		textures = [.. wads.Names.Where(n => n.StartsWith("ls_", StringComparison.OrdinalIgnoreCase) || n.StartsWith("cs_", StringComparison.OrdinalIgnoreCase)).Order()];
		Width = 1600;
		Height = 920;

		var toolbar = new WrapPanel { Margin = new Thickness(6) };
		foreach (string tool in Tools)
		{
			var button = new RadioButton { Content = tool, GroupName = "tool", IsChecked = tool == "select", Margin = new Thickness(4, 0) };
			button.IsCheckedChanged += (_, _) =>
			{
				if (button.IsChecked != true)
					return;
				top.Finish();
				top.Tool = tool;
				status.Text = tool switch
				{
					"select" => "drag features and the start; wheel: size, shift + wheel: height; Del removes",
					"start" => "click where the player starts; the wheel over it turns the view",
					"range" or "path" or "canyon" => $"{tool}: click the points, the right button ends the line",
					_ => $"click to place a {tool}",
				};
			};
			toolbar.Children.Add(button);
		}

		var views = new Grid { ColumnDefinitions = new ColumnDefinitions("*,4,*") };
		views.Children.Add(top);
		var splitter = new GridSplitter();
		Grid.SetColumn(splitter, 1);
		views.Children.Add(splitter);
		Grid.SetColumn(view, 2);
		views.Children.Add(view);

		var side = new ScrollViewer { Content = panel, Width = 350 };
		var dock = new DockPanel();
		DockPanel.SetDock(toolbar, Dock.Top);
		DockPanel.SetDock(status, Dock.Bottom);
		DockPanel.SetDock(side, Dock.Right);
		dock.Children.Add(toolbar);
		dock.Children.Add(status);
		dock.Children.Add(side);
		dock.Children.Add(views);
		Content = dock;

		view.Renderer.FogStart = 4000;
		view.Renderer.FogRange = 16000;
		top.Report = text => status.Text = text;
		top.Changing = Remember;
		top.Changed = structure =>
		{
			if (structure)
				FillFeatures();
			Rebuild();
		};
		top.Selection = () =>
		{
			filling = true;
			features.SelectedIndex = top.Selected;
			filling = false;
			FillValues();
		};
		features.SelectionChanged += (_, _) =>
		{
			if (filling)
				return;
			top.Selected = features.SelectedIndex;
			top.InvalidateVisual();
			FillValues();
		};
		plants.IsCheckedChanged += (_, _) => Rebuild();
		timer.Tick += (_, _) => Build();
		KeyDown += (_, e) =>
		{
			if (e.KeyModifiers != KeyModifiers.Control)
				return;
			if (e.Key == Key.Z)
				Undo();
			else if (e.Key == Key.S)
				Save(false);
			else return;
			e.Handled = true;
		};

		FillPanel();
		Rebuild();
	}

	void Remember()
	{
		// a turn of the wheel changes things step by step, one step back is enough for them
		undo.Push(project.Clone());
	}

	void Undo()
	{
		if (undo.Count == 0)
			return;
		project = undo.Pop();
		top.Selected = -1;
		FillPanel();
		Rebuild();
	}

	void Change(Action change, bool refill = false)
	{
		if (filling)
			return;
		Remember();
		change();
		if (refill)
			FillPanel();
		Rebuild();
	}

	void Rebuild()
	{
		Title = $"pxlandscape – {project.Name} – {gameDir}";
		timer.Stop();
		timer.Start();
	}

	async void Build()
	{
		timer.Stop();
		if (building)
		{
			pending = true;
			return;
		}
		building = true;
		try
		{
			var copy = project.Clone();
			bool grown = plants.IsChecked == true;
			var result = await Task.Run(() =>
			{
				var built = new Ground(copy, gameDir);
				var scene = new List<Instance> { new(looks.Model(built, copy), Vector3.Zero, 0, 1) };
				int total = 0;
				if (grown)
					scene.AddRange(built.Plants(library, copy, 12000, out total));
				return (built, scene, total);
			});
			ground = result.built;
			top.Show(project, result.built, looks);
			(view.Renderer.Horizon, view.Renderer.Zenith) = copy.Sky switch
			{
				"dusk" => (new Vector3(150, 80, 66), new Vector3(52, 40, 64)),
				"overcast" => (new Vector3(166, 172, 180), new Vector3(100, 108, 122)),
				_ => (new Vector3(178, 200, 222), new Vector3(74, 124, 196)),
			};
			Camera? camera = framed ? null : new Camera { Target = Vector3.Zero, Yaw = MathF.PI / 2, Pitch = 0.6f, Distance = copy.Terrain.Size[0] * 0.95f };
			framed = true;
			view.Show(result.scene, 0, camera);
			status.Text = $"heights {result.built.Low:0} to {result.built.High:0}, {result.built.Triangles.Count} ground triangles, {result.total} plants in the game";
		}
		catch (Exception e) when (e is IOException or InvalidDataException or ArgumentException)
		{
			status.Text = e.Message;
		}
		building = false;
		if (pending)
		{
			pending = false;
			Rebuild();
		}
	}

	static TextBlock Heading(string text) => new() { Text = text, FontWeight = FontWeight.Bold, Margin = new Thickness(0, 10, 0, 0) };

	static Button Action(string text, Action click)
	{
		var button = new Button { Content = text, Margin = new Thickness(0, 0, 4, 4) };
		button.Click += (_, _) => click();
		return button;
	}

	static Control Row(string name, Control input)
	{
		var row = new Grid { ColumnDefinitions = new ColumnDefinitions("110,*") };
		row.Children.Add(new TextBlock { Text = name, VerticalAlignment = VerticalAlignment.Center });
		Grid.SetColumn(input, 1);
		row.Children.Add(input);
		return row;
	}

	Control Number(string name, float value, float step, Action<float> set, float min = -100000, float max = 100000)
	{
		var box = new NumericUpDown
		{
			Value = (decimal)Math.Round(value, 3), Increment = (decimal)step, Minimum = (decimal)min, Maximum = (decimal)max,
			FormatString = "0.###", NumberFormat = NumberFormatInfo.InvariantInfo
		};
		box.ValueChanged += (_, _) =>
		{
			if (box.Value is { } v && (float)v != value)
				Change(() => set(value = (float)v));
		};
		return Row(name, box);
	}

	Control Choice(string name, IEnumerable<string> items, string selected, Action<string> set, bool refill = false)
	{
		var list = items.ToList();
		if (!list.Contains(selected, StringComparer.OrdinalIgnoreCase))
			list.Add(selected);
		var box = new ComboBox { ItemsSource = list, HorizontalAlignment = HorizontalAlignment.Stretch };
		box.SelectedIndex = list.FindIndex(i => i.Equals(selected, StringComparison.OrdinalIgnoreCase));
		box.SelectionChanged += (_, _) =>
		{
			if (box.SelectedItem is string item && !item.Equals(selected, StringComparison.OrdinalIgnoreCase))
				Change(() => set(selected = item), refill);
		};
		return Row(name, box);
	}

	void FillPanel()
	{
		bool before = filling;
		filling = true;
		panel.Children.Clear();
		var spec = project.Terrain;

		var template = new ComboBox { ItemsSource = Templates.Names, SelectedIndex = 0, HorizontalAlignment = HorizontalAlignment.Stretch };
		var seed = new NumericUpDown { Value = spec.Seed, Minimum = 1, Maximum = 99999, Increment = 1, FormatString = "0" };
		void FromTemplate() => Change(() =>
		{
			project = Templates.Make((string)template.SelectedItem!, (int)(seed.Value ?? 1));
			file = null;
			top.Selected = -1;
			framed = false;
		}, true);
		var name = new TextBox { Text = project.Name };
		name.TextChanged += (_, _) =>
		{
			if (!filling)
				project.Name = name.Text ?? "";
		};

		panel.Children.Add(Heading("new from a template"));
		template.SelectedIndex = Math.Max(0, Array.IndexOf(Templates.Names, project.Name.Replace('_', ' ')));
		panel.Children.Add(Row("template", template));
		panel.Children.Add(Row("seed", seed));
		var make = new WrapPanel();
		make.Children.Add(Action("create", FromTemplate));
		make.Children.Add(Action("other seed", () =>
		{
			seed.Value = Random.Shared.Next(1, 10000);
			FromTemplate();
		}));
		panel.Children.Add(make);

		panel.Children.Add(Heading("map"));
		panel.Children.Add(Row("name", name));
		var files = new WrapPanel();
		files.Children.Add(Action("open…", Open));
		files.Children.Add(Action("save", () => Save(false)));
		files.Children.Add(Action("save as…", () => Save(true)));
		files.Children.Add(Action("undo", Undo));
		files.Children.Add(Action("export .map", () => Write(false)));
		files.Children.Add(Action("export + compile", () => Write(true)));
		panel.Children.Add(files);
		panel.Children.Add(Choice("size", ["4096", "6144", "8192", "12288", "16384"], spec.Size[0].ToString(CultureInfo.InvariantCulture), v => Resize(float.Parse(v, CultureInfo.InvariantCulture), spec.Cell), true));
		panel.Children.Add(Choice("cell", ["64", "96", "128", "192", "256"], spec.Cell.ToString(CultureInfo.InvariantCulture), v => Resize(spec.Size[0], float.Parse(v, CultureInfo.InvariantCulture)), true));
		panel.Children.Add(Number("base height", spec.Base, 32, v => project.Terrain.Base = v));
		panel.Children.Add(Choice("sky", Assets.Skies, project.Sky, v => project.Sky = v));
		panel.Children.Add(Number("fog", project.Fog, 1, v => project.Fog = v, 0, 100));
		var water = new CheckBox { Content = "water", IsChecked = spec.Water != null };
		water.IsCheckedChanged += (_, _) => Change(() => project.Terrain.Water = water.IsChecked == true ? new WaterLevel { Texture = Assets.Water, Level = MathF.Round((ground?.Low ?? 0) + 120) } : null, true);
		panel.Children.Add(water);
		if (spec.Water != null)
		{
			panel.Children.Add(Number("water level", spec.Water.Level, 16, v => project.Terrain.Water!.Level = v));
			string texture = spec.Water.Texture;
			var lilies = project.Vegetation.FirstOrDefault(g => g.Texture.Equals(texture, StringComparison.OrdinalIgnoreCase));
			var floating = new[] { "none" }.Concat(library.Visible(library.Files[0]).Keys.Where(k => library.Resolve(library.Files[0], k) is { Count: > 0 } all && all.All(p => p.Floating)));
			panel.Children.Add(Choice("water plants", floating, lilies?.Profile ?? "none", v => Grow(texture, v), true));
			if (lilies != null)
				panel.Children.Add(Number("density", lilies.Factor, 0.1f, v => project.Vegetation.First(g => g.Texture.Equals(texture, StringComparison.OrdinalIgnoreCase)).Factor = v, 0.05f, 4));
		}
		(plants.Parent as Panel)?.Children.Remove(plants);
		panel.Children.Add(plants);

		panel.Children.Add(Heading("features (applied from top to bottom)"));
		(features.Parent as Panel)?.Children.Remove(features);
		panel.Children.Add(features);
		var order = new WrapPanel();
		order.Children.Add(Action("up", () => Move(-1)));
		order.Children.Add(Action("down", () => Move(1)));
		order.Children.Add(Action("remove", Remove));
		var add = new ComboBox { ItemsSource = Global, PlaceholderText = "add for the whole map…", Width = 210 };
		add.SelectionChanged += (_, _) =>
		{
			if (add.SelectedItem is string type)
			{
				add.SelectedIndex = -1;
				AddGlobal(type);
			}
		};
		order.Children.Add(add);
		panel.Children.Add(order);
		(values.Parent as Panel)?.Children.Remove(values);
		panel.Children.Add(values);

		panel.Children.Add(Heading("ground (the first rule which fits wins)"));
		for (int i = 0; i < spec.Materials.Count; i++)
		{
			int index = i;
			var m = spec.Materials[i];
			var box = new StackPanel { Spacing = 3, Margin = new Thickness(0, 0, 0, 8) };
			box.Children.Add(Choice("texture", textures, m.Texture, v => Rename(index, v), true));
			if (i < spec.Materials.Count - 1)
			{
				box.Children.Add(Number("from slope °", m.Slope[0], 2, v => project.Terrain.Materials[index].Slope[0] = v, 0, 90));
				box.Children.Add(Number("above height", Math.Max(m.Height[0], -9999), 32, v => project.Terrain.Materials[index].Height[0] = v));
				box.Children.Add(Number("below height", Math.Min(m.Height[1], 9999), 32, v => project.Terrain.Materials[index].Height[1] = v));
			}
			var growth = project.Vegetation.FirstOrDefault(g => g.Texture.Equals(m.Texture, StringComparison.OrdinalIgnoreCase));
			var profiles = new[] { "none" }.Concat(library.Visible(library.Files[0]).Keys);
			box.Children.Add(Choice("vegetation", profiles, growth?.Profile ?? "none", v => Grow(m.Texture, v), true));
			if (growth != null)
				box.Children.Add(Number("density", growth.Factor, 0.05f, v => project.Vegetation.First(g => g.Texture.Equals(m.Texture, StringComparison.OrdinalIgnoreCase)).Factor = v, 0.01f, 4));
			if (spec.Materials.Count > 1)
				box.Children.Add(Action("remove rule", () => Change(() => project.Terrain.Materials.RemoveAt(index), true)));
			panel.Children.Add(box);
		}
		panel.Children.Add(Action("add rule", () => Change(() => project.Terrain.Materials.Insert(0, new Material { Texture = "ls_rock", Scale = 1.5f, Slope = [35, 90] }), true)));

		panel.Children.Add(Heading("loose rocks"));
		var rocks = spec.Rocks.Count > 0 ? spec.Rocks[0].Count : 0;
		panel.Children.Add(Number("count", rocks, 10, v =>
		{
			var t = project.Terrain;
			if (t.Rocks.Count == 0)
				t.Rocks.Add(new Scatter { Texture = "ls_rockdark", Radius = [14, 70] });
			t.Rocks[0].Count = (int)v;
			float margin = t.Size[0] * 0.1f;
			t.Rocks[0].Rect = [t.Min[0] + margin, t.Min[1] + margin, t.Min[0] + t.Size[0] - margin, t.Min[1] + t.Size[1] - margin];
		}, 0, 2000));

		filling = before;
		FillFeatures();
	}

	void Resize(float size, float cell)
	{
		var spec = project.Terrain;
		float old = spec.Size[0];
		float cells = MathF.Round(size / cell / 2) * 2;
		spec.Cell = (int)cell;
		spec.Size = [cells * cell, cells * cell];
		spec.Min = [-cells / 2 * cell, -cells / 2 * cell];
		// the landscape keeps its look, only larger or smaller
		float factor = spec.Size[0] / old;
		if (MathF.Abs(factor - 1) < 0.1f)
			return;
		foreach (var f in spec.Features)
		{
			f.At = [.. f.At.Select(v => v * factor)];
			f.Radius = [.. f.Radius.Select(v => v * factor)];
			f.Points = [.. f.Points.Select(p => p.Length > 2 ? new[] { p[0] * factor, p[1] * factor, p[2] } : [p[0] * factor, p[1] * factor])];
			f.Rect = f.Rect?.Select(v => v * factor).ToArray();
			if (f.Type is "range" or "border")
				f.Width *= factor;
		}
		foreach (var rocks in spec.Rocks)
			rocks.Rect = [.. rocks.Rect.Select(v => v * factor)];
		project.Start = [project.Start[0] * factor, project.Start[1] * factor, project.Start[2]];
		framed = false;
	}

	void Rename(int index, string texture)
	{
		var m = project.Terrain.Materials[index];
		string old = m.Texture;
		m.Texture = texture;
		if (!project.Terrain.Materials.Any(o => o.Texture.Equals(old, StringComparison.OrdinalIgnoreCase)))
			foreach (var growth in project.Vegetation.Where(g => g.Texture.Equals(old, StringComparison.OrdinalIgnoreCase)))
				growth.Texture = texture;
	}

	void Grow(string texture, string profile)
	{
		var growth = project.Vegetation.FirstOrDefault(g => g.Texture.Equals(texture, StringComparison.OrdinalIgnoreCase));
		if (profile == "none")
			project.Vegetation.Remove(growth!);
		else if (growth == null)
			project.Vegetation.Add(new Growth { Texture = texture, Profile = profile, Factor = 0.2f });
		else
			growth.Profile = profile;
	}

	void FillFeatures()
	{
		bool before = filling;
		filling = true;
		features.ItemsSource = project.Terrain.Features.Select((f, i) => $"{i + 1}. {f.Type}").ToList();
		features.SelectedIndex = top.Selected;
		filling = before;
		FillValues();
	}

	void FillValues()
	{
		values.Children.Clear();
		int index = top.Selected;
		if (index < 0 || index >= project.Terrain.Features.Count)
			return;
		var f = project.Terrain.Features[index];
		Feature Now() => project.Terrain.Features[index];
		bool before = filling;
		filling = true;
		void Value(string name, float value, float step, Action<Feature, float> set) => values.Children.Add(Number(name, value, step, v => set(Now(), v)));
		string[] fields = f.Type switch
		{
			"noise" or "ridges" => ["height", "scale", "octaves"],
			"mountain" => ["radius", "height", "rough", "scale"],
			"peaks" => ["count", "radius", "height", "rough", "scale", "seed"],
			"volcano" => ["radius", "height", "depth", "rough"],
			"crater" => ["radius", "depth", "height", "rough"],
			"mesa" => ["radius", "height", "falloff", "rough"],
			"range" => ["width", "height", "rough", "scale"],
			"canyon" => ["width", "depth", "falloff", "rough", "step", "amount"],
			"border" => ["height", "width", "rough", "scale"],
			"flatten" => ["radius", "height", "falloff"],
			"path" => ["width", "falloff"],
			"terrace" => ["step", "amount"],
			"smooth" => ["amount", "iterations"],
			"erosion" => ["iterations", "amount"],
			_ => ["height"],
		};
		foreach (string field in fields)
			switch (field)
			{
			case "height": Value("height", f.Height, 16, (g, v) => g.Height = v); break;
			case "depth": Value("depth", f.Depth, 16, (g, v) => g.Depth = v); break;
			case "radius": Value("radius", f.Radius[0], 32, (g, v) => g.Radius = [.. g.Radius.Select(r => r * MathF.Max(v, 1) / MathF.Max(g.Radius[0], 1))]); break;
			case "width": Value("width", f.Width, 32, (g, v) => g.Width = MathF.Max(v, 1)); break;
			case "falloff": Value("falloff", f.Falloff, 32, (g, v) => g.Falloff = MathF.Max(v, 0)); break;
			case "rough": Value("roughness", f.Rough, 0.05f, (g, v) => g.Rough = v); break;
			case "scale": Value("detail size", f.Scale, 50, (g, v) => g.Scale = MathF.Max(v, 1)); break;
			case "octaves": Value("octaves", f.Octaves, 1, (g, v) => g.Octaves = Math.Clamp((int)v, 1, 8)); break;
			case "count": Value("count", f.Count, 1, (g, v) => g.Count = Math.Clamp((int)v, 1, 200)); break;
			case "seed": Value("seed", f.Seed, 1, (g, v) => g.Seed = (int)v); break;
			case "step": Value(f.Type == "canyon" ? "layers (0/1)" : "step", f.Step, f.Type == "canyon" ? 1 : 16, (g, v) => g.Step = MathF.Max(v, g.Type == "canyon" ? 0 : 1)); break;
			case "amount": Value("strength", f.Amount, 0.05f, (g, v) => g.Amount = Math.Clamp(v, 0, 1)); break;
			case "iterations": Value("iterations", f.Iterations, 1, (g, v) => g.Iterations = Math.Clamp((int)v, 0, 50)); break;
			}
		filling = before;
	}

	async void AddGlobal(string type)
	{
		var f = new Feature { Type = type };
		var spec = project.Terrain;
		switch (type)
		{
		case "noise": f.Height = 60; f.Scale = 800; break;
		case "ridges": f.Height = 150; f.Scale = 900; break;
		case "peaks": f.Count = 6; f.Radius = [800]; f.Height = 500; f.Rough = 0.55f; f.Scale = 650; break;
		case "border": f.Height = 320; f.Width = 850; f.Rough = 0.6f; f.Scale = 900; break;
		case "terrace": f.Step = 96; f.Amount = 0.7f; break;
		case "smooth": f.Amount = 0.35f; f.Iterations = 1; break;
		case "erosion": f.Iterations = 6; f.Amount = 0.35f; break;
		case "heightmap":
			var picked = await StorageProvider.OpenFilePickerAsync(new FilePickerOpenOptions { Title = "gray picture (PNG)" });
			if (picked.Count == 0 || picked[0].TryGetLocalPath() is not { } image)
				return;
			f.File = image;
			f.Height = 600;
			break;
		}
		Remember();
		spec.Features.Add(f);
		top.Selected = spec.Features.Count - 1;
		FillFeatures();
		Rebuild();
	}

	void Move(int by)
	{
		var list = project.Terrain.Features;
		int i = top.Selected;
		if (i < 0 || i + by < 0 || i >= list.Count || i + by >= list.Count)
			return;
		Remember();
		(list[i], list[i + by]) = (list[i + by], list[i]);
		top.Selected = i + by;
		FillFeatures();
		Rebuild();
	}

	void Remove()
	{
		if (top.Selected < 0 || top.Selected >= project.Terrain.Features.Count)
			return;
		Remember();
		project.Terrain.Features.RemoveAt(top.Selected);
		top.Selected = -1;
		FillFeatures();
		Rebuild();
	}

	async void Open()
	{
		var picked = await StorageProvider.OpenFilePickerAsync(new FilePickerOpenOptions { Title = "open a landscape", FileTypeFilter = [new FilePickerFileType("landscape") { Patterns = ["*.json"] }] });
		if (picked.Count == 0 || picked[0].TryGetLocalPath() is not { } path)
			return;
		try
		{
			var loaded = Project.Load(path);
			loaded.Terrain.Validate();
			Remember();
			project = loaded;
			file = path;
			top.Selected = -1;
			framed = false;
			FillPanel();
			Rebuild();
		}
		catch (Exception e) when (e is IOException or InvalidDataException or System.Text.Json.JsonException)
		{
			status.Text = e.Message;
		}
	}

	async void Save(bool ask)
	{
		string? path = file;
		if (ask || path == null)
		{
			Directory.CreateDirectory(Path.Combine(gameDir, "maps"));
			var picked = await StorageProvider.SaveFilePickerAsync(new FilePickerSaveOptions
			{
				Title = "save the landscape",
				SuggestedFileName = project.Name + ".landscape.json",
				SuggestedStartLocation = await StorageProvider.TryGetFolderFromPathAsync(Path.Combine(gameDir, "maps"))
			});
			path = picked?.TryGetLocalPath();
		}
		if (path == null)
			return;
		try
		{
			project.Save(path);
			file = path;
			status.Text = $"saved {path}";
		}
		catch (IOException e)
		{
			status.Text = e.Message;
		}
	}

	async void Write(bool compile)
	{
		try
		{
			status.Text = "writing the map …";
			var copy = project.Clone();
			var (path, brushes) = await Task.Run(() => (Export.Map(copy, gameDir, out int count), count));
			project.Save(Path.ChangeExtension(path, ".landscape.json"));
			status.Text = $"{path}: {brushes} brushes";
			if (!compile)
				return;
			string? compilers = Compiler.FindCompilers(gameDir);
			if (compilers == null)
				status.Text += " – no map compilers found (mod/sdk)";
			else if (await Compiler.Compile(compilers, path, text => status.Text = text))
				status.Text += $" – play it with: map {copy.Name}";
		}
		catch (Exception e) when (e is IOException or InvalidDataException or UnauthorizedAccessException or System.ComponentModel.Win32Exception)
		{
			status.Text = e.Message;
		}
	}
}
