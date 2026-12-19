class FCR_Color
{
	static bool Number(string s, int max)
	{
		if (s.IsEmpty() || s.Length() > 9) return false;
		for (int i = 0; i < s.Length(); i++)
			if (s.ToAscii(i) < 48 || s.ToAscii(i) > 57) return false;
		return s.ToInt() <= max;
	}

	static bool Valid(string rgba)
	{
		array<string> channels = {};
		rgba.Split(" ", channels, true);
		if (channels.Count() != 4) return false;
		foreach (string channel : channels)
			if (!Number(channel, 255)) return false;
		return true;
	}

	static Color Read(string rgba)
	{
		if (!Valid(rgba)) return Color.White;
		array<string> c = {};
		rgba.Split(" ", c, true);
		return Color.FromSRGBA(c[0].ToInt(), c[1].ToInt(), c[2].ToInt(), c[3].ToInt());
	}
}
