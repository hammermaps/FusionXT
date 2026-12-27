using System.Runtime.InteropServices;
using System.Text.Json.Nodes;
using Avalonia;
using Avalonia.Controls;
using Avalonia.Controls.Templates;
using Avalonia.Layout;
using Avalonia.Media;
using Avalonia.Media.Imaging;
using Avalonia.Platform;
using PxMapTools;

namespace PxData;

/// <summary>sound/materials.json: each entry is a texture and the material which it is.</summary>
public sealed class MaterialsView : DockPanel
{
	sealed record Entry(string Texture, string Group);

	readonly JsonObject textures;
	readonly Action changed;
	readonly List<MaterialName> materials;
	readonly WadReader wads = new();
	readonly List<string> wadNames = [];

	readonly ListBox entries = new() { SelectionMode = SelectionMode.Multiple };
	readonly ListBox open = new() { SelectionMode = SelectionMode.Multiple };
	readonly TextBox filter = new() { PlaceholderText = "filter the entries…" };
	readonly TextBox search = new() { PlaceholderText = "filter the textures…" };
	readonly TextBox name = new() { PlaceholderText = "texture name" };
	readonly ComboBox material = new() { HorizontalAlignment = HorizontalAlignment.Stretch };
	readonly CheckBox prefix = new() { Content = "all names which begin like this (*)" };
	readonly Image preview = new() { Width = 192, Height = 192, Stretch = Stretch.Uniform };
	readonly TextBlock info = new() { TextWrapping = TextWrapping.Wrap };

	public MaterialsView(string gameDir, JsonObject root, Action changed)
	{
		this.changed = changed;
		if (root["textures"] is not JsonObject list)
			root["textures"] = list = [];
		textures = list;
		materials = Materials.Read(gameDir);
		foreach (string folder in new[] { gameDir, Path.Combine(gameDir, "../valve") })
		{
			if (!Directory.Exists(folder))
				continue;
			foreach (string wad in Directory.GetFiles(folder, "*.wad").Order())
			{
				try { wads.Open(wad); }
				catch (InvalidDataException) { }
			}
		}
		wadNames.AddRange(wads.Names.Order(StringComparer.OrdinalIgnoreCase));
		material.ItemsSource = materials;
		material.SelectedIndex = 0;

		var add = new Button { Content = "set material", HorizontalAlignment = HorizontalAlignment.Stretch };
		add.Click += (_, _) => Assign();
		var remove = new Button { Content = "remove selected entries", HorizontalAlignment = HorizontalAlignment.Stretch };
		remove.Click += (_, _) => Remove();

		var side = new StackPanel { Width = 260, Spacing = 8, Margin = new Thickness(8) };
		side.Children.Add(new TextBlock { Text = "Texture", FontWeight = FontWeight.Bold });
		side.Children.Add(name);
		side.Children.Add(prefix);
		side.Children.Add(new Border { BorderBrush = Brushes.Gray, BorderThickness = new Thickness(1), HorizontalAlignment = HorizontalAlignment.Left, Child = preview });
		side.Children.Add(info);
		side.Children.Add(new TextBlock { Text = "Material", FontWeight = FontWeight.Bold });
		side.Children.Add(material);
		side.Children.Add(add);
		side.Children.Add(remove);
		SetDock(side, Dock.Right);
		Children.Add(side);

		var columns = new Grid { ColumnDefinitions = new ColumnDefinitions("*,8,*") };
		columns.Children.Add(Column("entries of the file (texture → material)", filter, entries));
		var right = Column($"textures of the WAD files without material ({wadNames.Count} textures)", search, open);
		Grid.SetColumn(right, 2);
		columns.Children.Add(right);
		Children.Add(columns);

		entries.ItemTemplate = new FuncDataTemplate<Entry>((e, _) => new TextBlock { Text = e == null ? "" : $"{e.Texture,-18} →  {Describe(e.Group)}", FontFamily = new FontFamily("monospace") });
		filter.TextChanged += (_, _) => FillEntries();
		search.TextChanged += (_, _) => FillOpen();
		name.TextChanged += (_, _) => ShowTexture((name.Text ?? "").TrimEnd('*'));
		entries.SelectionChanged += (_, _) =>
		{
			if (entries.SelectedItem is not Entry e)
				return;
			name.Text = e.Texture.TrimEnd('*');
			prefix.IsChecked = e.Texture.EndsWith('*');
			material.SelectedItem = materials.FirstOrDefault(m => m.Is(e.Group));
		};
		open.SelectionChanged += (_, _) =>
		{
			if (open.SelectedItem is string texture)
			{
				name.Text = texture;
				prefix.IsChecked = false;
			}
		};
		FillEntries();
		FillOpen();
	}

	static Control Column(string title, TextBox box, ListBox list)
	{
		var panel = new DockPanel { Margin = new Thickness(4) };
		var head = new StackPanel { Spacing = 4 };
		head.Children.Add(new TextBlock { Text = title, FontWeight = FontWeight.Bold });
		head.Children.Add(box);
		SetDock(head, Dock.Top);
		panel.Children.Add(head);
		panel.Children.Add(list);
		return panel;
	}

	string Describe(string group) => materials.FirstOrDefault(m => m.Is(group))?.ToString() ?? $"{group}  (unknown material)";

	IEnumerable<Entry> All() => textures.SelectMany(g => (g.Value as JsonArray ?? []).Select(t => new Entry(t?.ToString() ?? "", g.Key)));

	void FillEntries()
	{
		string wanted = filter.Text ?? "";
		entries.ItemsSource = All().Where(e => e.Texture.Contains(wanted, StringComparison.OrdinalIgnoreCase) || Describe(e.Group).Contains(wanted, StringComparison.OrdinalIgnoreCase))
			.OrderBy(e => e.Texture, StringComparer.OrdinalIgnoreCase).ToList();
	}

	void FillOpen()
	{
		var full = All().Where(e => !e.Texture.EndsWith('*')).Select(e => Materials.TextureKey(e.Texture)).ToHashSet();
		var starts = All().Where(e => e.Texture.EndsWith('*')).Select(e => Materials.TextureKey(e.Texture.TrimEnd('*'), 12)).ToHashSet();
		string wanted = search.Text ?? "";
		open.ItemsSource = wadNames.Where(n => n.Contains(wanted, StringComparison.OrdinalIgnoreCase)
			&& !full.Contains(Materials.TextureKey(n)) && !starts.Contains(Materials.TextureKey(n, 12))).ToList();
	}

	void ShowTexture(string texture)
	{
		var found = wads.Read(texture);
		if (found == null)
		{
			preview.Source = null;
			info.Text = texture.Length == 0 ? "" : "not in the WAD files of the game";
			return;
		}
		var bitmap = new WriteableBitmap(new PixelSize(found.Width, found.Height), new Vector(96, 96), PixelFormat.Rgba8888, AlphaFormat.Unpremul);
		using (var buffer = bitmap.Lock())
		{
			var row = new byte[found.Width * 4];
			for (int y = 0; y < found.Height; y++)
			{
				for (int x = 0; x < found.Width; x++)
				{
					int at = (y * found.Width + x) * found.Channels;
					(row[x * 4], row[x * 4 + 1], row[x * 4 + 2]) = (found.Pixels[at], found.Pixels[at + 1], found.Pixels[at + 2]);
					row[x * 4 + 3] = found.Channels == 4 ? found.Pixels[at + 3] : (byte)255;
				}
				Marshal.Copy(row, 0, buffer.Address + y * buffer.RowBytes, row.Length);
			}
		}
		preview.Source = bitmap;
		info.Text = $"{found.Width} × {found.Height}";
	}

	void Assign()
	{
		if (material.SelectedItem is not MaterialName chosen)
			return;
		// what is selected on the right, else the name in the box
		var names = open.SelectedItems!.Cast<string>().ToList();
		if (names.Count <= 1)
			names = [(name.Text ?? "").Trim()];
		if (names.Any(n => n.Length == 0 || n.Contains(' ')))
		{
			info.Text = "enter a texture name without spaces";
			return;
		}
		string group = textures.Select(g => g.Key).FirstOrDefault(chosen.Is) ?? (chosen.Letter.Length > 0 ? chosen.Letter : chosen.Name);
		if (textures[group] is not JsonArray list)
			textures[group] = list = [];
		foreach (string n in names)
		{
			string entry = prefix.IsChecked == true ? n.TrimEnd('*') + "*" : n;
			Drop(entry);
			list.Add(entry);
		}
		Done($"{names.Count} × {chosen}");
	}

	void Drop(string texture)
	{
		foreach (var (_, value) in textures)
			if (value is JsonArray list)
				for (int i = list.Count - 1; i >= 0; i--)
					if (string.Equals(list[i]?.ToString(), texture, StringComparison.OrdinalIgnoreCase))
						list.RemoveAt(i);
	}

	void Remove()
	{
		var selected = entries.SelectedItems!.Cast<Entry>().ToList();
		foreach (var e in selected)
			Drop(e.Texture);
		if (selected.Count > 0)
			Done($"{selected.Count} removed");
	}

	void Done(string text)
	{
		foreach (string empty in textures.Where(g => g.Value is JsonArray { Count: 0 }).Select(g => g.Key).ToList())
			textures.Remove(empty);
		changed();
		FillEntries();
		FillOpen();
		info.Text = text;
	}
}
