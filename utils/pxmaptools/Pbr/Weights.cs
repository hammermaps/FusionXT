// Copyright (C) 2027 PrimeXT contributors
// SPDX-License-Identifier: GPL-3.0-or-later

using System.Collections;
using System.IO.Compression;
using Razorvine.Pickle;
using static TorchSharp.torch;

namespace PxPbr;

/// <summary>
/// Reads the float weights of a .pth file: a ZIP with a pickle and the raw data. Only the constructors registered
/// here are known, nothing else of the file is executed.
/// </summary>
static class Weights
{
	// an ordered dictionary of Python, which may get attributes
	public sealed class Table : Hashtable
	{
		public void __setstate__(Hashtable state) { }
	}

	sealed class TableMaker : IObjectConstructor
	{
		public object construct(object[] args) => new Table();
	}

	sealed class TensorMaker : IObjectConstructor
	{
		// arguments: storage, offset, sizes, strides, ...
		public object construct(object[] args) => new Entry((string)args[0], Convert.ToInt64(args[1]), Longs(args[2]), Longs(args[3]));

		static long[] Longs(object value) => ((object[])value).Select(Convert.ToInt64).ToArray();
	}

	public sealed record Entry(string Storage, long Offset, long[] Size, long[] Stride);

	sealed class Reader : Unpickler
	{
		protected override object persistentLoad(object id)
		{
			var parts = (object[])id;
			return (string)parts[2];
		}
	}

	static Weights()
	{
		Unpickler.registerConstructor("collections", "OrderedDict", new TableMaker());
		Unpickler.registerConstructor("torch._utils", "_rebuild_tensor_v2", new TensorMaker());
	}

	public static Dictionary<string, Tensor> Load(string path, Device device)
	{
		using var zip = ZipFile.OpenRead(path);
		var pickle = zip.Entries.First(e => e.FullName.EndsWith("/data.pkl"));
		string prefix = pickle.FullName[..^"data.pkl".Length];

		object root;
		using (var stream = pickle.Open())
		using (var reader = new Reader())
			root = reader.load(stream);

		var result = new Dictionary<string, Tensor>();
		Collect((IDictionary)root);
		return result;

		void Collect(IDictionary table)
		{
			foreach (DictionaryEntry item in table)
			{
				if (item.Value is IDictionary inner && (string)item.Key is "params_ema" or "params" or "state_dict")
					Collect(inner);
				else if (item.Value is Entry entry)
					result[(string)item.Key] = Read(entry).to(device);
			}
		}

		Tensor Read(Entry entry)
		{
			var file = zip.GetEntry(prefix + "data/" + entry.Storage) ?? throw new InvalidDataException($"{path}: data is missing");
			var bytes = new byte[file.Length];
			using (var stream = file.Open())
				stream.ReadExactly(bytes);

			long count = entry.Size.Aggregate(1L, (a, b) => a * b);
			var values = new float[count];
			var index = new long[entry.Size.Length];
			for (long i = 0; i < count; i++)
			{
				long at = entry.Offset;
				for (int d = 0; d < index.Length; d++)
					at += index[d] * entry.Stride[d];
				values[i] = BitConverter.ToSingle(bytes, checked((int)(at * 4)));
				for (int d = index.Length - 1; d >= 0 && ++index[d] == entry.Size[d]; d--)
					index[d] = 0;
			}
			return tensor(values, entry.Size);
		}
	}
}
