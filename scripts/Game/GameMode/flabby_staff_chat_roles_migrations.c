// Raw snapshots retain whitespace and distinguish absent files from empty files.
class FCR_Snapshot : Managed
{
	int serial;
	int step;
	ref array<bool> present = {};
	ref array<string> contents = {};

	static bool ReadText(string path, out string value)
	{
		FileHandle file = FileIO.OpenFile(path,FileMode.READ);
		if (!file) return false;
		int size = file.GetLength();
		value = "";
		if (size > 0) file.Read(value,size);
		file.Close();
		return value.Length() == size;
	}

	static bool Put(string path, string value)
	{
		FileHandle file = FileIO.OpenFile(path,FileMode.WRITE);
		if (!file) return false;
		if (value.Length()) file.Write(value,value.Length());
		file.Close();
		string check;
		return ReadText(path,check) && check == value;
	}

	bool Capture(array<string> paths)
	{
		foreach (string path : paths)
		{
			bool exists = FileIO.FileExists(path);
			string value = "";
			if (exists && !ReadText(path,value)) return false;
			present.Insert(exists);
			contents.Insert(value);
		}
		return true;
	}

	bool Matches(array<string> paths)
	{
		FCR_Snapshot check = new FCR_Snapshot();
		return check.Capture(paths) && Same(check);
	}

	bool Same(FCR_Snapshot other)
	{
		if (!other || other.contents.Count()!=3 || other.present.Count()!=3) return false;
		for (int i=0; i<3; i++)
			if (present[i]!=other.present[i] || contents[i]!=other.contents[i]) return false;
		return true;
	}

	static FCR_Snapshot Load(string path)
	{
		JsonLoadContext r = new JsonLoadContext();
		FCR_Snapshot old;
		if (!r.LoadFromFile(path) || !r.ReadValue("snapshot",old) || !old || !old.contents || !old.present) return null;
		if (old.serial<1 || old.step<0 || old.present.Count()!=3 || old.contents.Count()!=3) return null;
		return old;
	}

	bool Save(string path)
	{
		JsonSaveContext w = new JsonSaveContext();
		FCR_Snapshot snapshot = this;
		if (!w.WriteValue("configVersion",FCR_Registry.LATEST) || !w.WriteValue("snapshot",snapshot) || !w.SaveToFile(path)) return false;
		FCR_Snapshot check = Load(path);
		return Same(check) && check.serial==serial && check.step==step;
	}

	bool Restore(array<string> paths)
	{
		foreach (int i, string path : paths)
		{
			if (present[i])
			{
				if (!Put(path,contents[i])) return false;
			}
			else if (FileIO.FileExists(path) && !FileIO.DeleteFile(path)) return false;
		}
		return Matches(paths);
	}
}

class FCR_Batch
{
	ref array<string> paths = {};
	ref array<int> versions = {};
	ref array<string> output = {};
	ref array<bool> repair = {};
	ref FCR_Snapshot source;
	string journal;
	string error;
	int target;
#ifdef WORKBENCH
	int failAfter = -1;
#endif
	bool denied;

	// -1 means malformed JSON. Invalid version fields must never trigger regeneration.
	int Version(string raw, string path)
	{
		JsonLoadContext r = new JsonLoadContext();
		if (raw.Trim().IsEmpty() || !r.LoadFromString(raw)) return -1;
		if (!r.DoesKeyExist("configVersion"))
		{
			if (raw.Contains("\"configVersion\""))
			{
				error = path+" ambiguous version key";
				return -2;
			}
			return 0;
		}
		int v;
		int key = raw.IndexOf("\"configVersion\"");
		int colon = raw.IndexOfFrom(key+1,":")+1;
		int end = colon;
		while (end<raw.Length() && raw[end]!="," && raw[end]!="}") end++;
		if (!r.ReadValue("configVersion",v) || key<0 || colon<=0 || raw.Substring(colon,end-colon).Trim()!=v.ToString() || v<0 || v>FCR_Registry.LATEST || raw.IndexOfFrom(key+1,"\"configVersion\"")>=0)
		{
			error = path+" invalid or unsupported version "+v.ToString()+", supported through "+FCR_Registry.LATEST.ToString();
			return -2;
		}
		return v;
	}

	bool Inspect()
	{
		source = new FCR_Snapshot();
		if (!source.Capture(paths)) return false;
		versions.Clear();
		foreach (int i, string path : paths)
		{
			int v = -1;
			if (source.present[i]) v = Version(source.contents[i],path);
			if (v == -2) return false;
			versions.Insert(v);
		}
		return true;
	}

	bool Compatible(string path)
	{
		if (!FileIO.FileExists(path)) return true;
		string raw;
		return FCR_Snapshot.ReadText(path,raw) && Version(raw,path)>=0;
	}

	bool Recover(string pending)
	{
		journal = pending+".migration.json";
		if (!Inspect() || !Compatible(pending) || !Compatible(journal)) return false;
		if (!FileIO.FileExists(journal)) return true;
		if (FileIO.FileExists(pending)) return false;
		FCR_Snapshot old = FCR_Snapshot.Load(journal);
		if (!old || old.step>FCR_Registry.LATEST) return false;
		foreach (int i, string raw : old.contents)
			if (old.present[i] && Version(raw,paths[i]) == -2) return false;
		return old.Restore(paths) && FileIO.DeleteFile(journal);
	}

	bool Decode(int index, string raw, FCR_State state)
	{
		JsonLoadContext r = new JsonLoadContext();
		if (!r.LoadFromString(raw)) return false;
		if (index==0)
		{
			if (!r.StartObject("pConfig") || !r.DoesKeyExist("m_aRoles") || !r.DoesKeyExist("m_aPlayers") || !r.EndObject()) return false;
			return r.ReadValue("pConfig",state.config) && FCR_Roles.Valid(state);
		}
		if (index==1) return r.ReadValue("managers",state.managers) && FCR_Roles.Valid(state);
		if (!r.ReadValue("history",state.archive) || !state.archive || !state.archive.profiles || !state.archive.events) return false;
		foreach (FCR_Visit p : state.archive.profiles)
			if (!p || !FCR_Edit.ValidUID(p.uid)) return false;
		foreach (FCR_Record e : state.archive.events)
			if (!e) return false;
		return true;
	}

	bool Validate()
	{
		FCR_State state = new FCR_State();
		foreach (int i, string raw : output)
			if (!Decode(i,raw,state)) return false;
		return FCR_Roles.Valid(state);
	}

	string DefaultFile(int index)
	{
		FCR_State defaults = new FCR_State();
		PrettyJsonSaveContext w = new PrettyJsonSaveContext();
		w.WriteValue("configVersion",FCR_Registry.LATEST);
		if (index==0) w.WriteValue("pConfig",defaults.config);
		if (index==1) w.WriteValue("managers",defaults.managers);
		if (index==2) w.WriteValue("history",defaults.archive);
		return w.SaveToString();
	}

	bool Eligible(int index)
	{
		return versions[index]==target-1;
	}

	// Change the envelope without reserialising the user's nested data.
	string Stamp(string raw)
	{
		int pos = raw.IndexOf("\"configVersion\"");
		if (pos<0)
		{
			int start = raw.IndexOf("{")+1;
			return raw.Substring(0,start)+"\n    \"configVersion\": "+target.ToString()+","+raw.Substring(start,raw.Length()-start);
		}
		int colon = raw.IndexOfFrom(pos,":")+1;
		int end = colon;
		while (end<raw.Length() && raw[end]!="," && raw[end]!="}") end++;
		return raw.Substring(0,colon)+" "+target.ToString()+raw.Substring(end,raw.Length()-end);
	}

	string Slot(int number)
	{
		return journal+".backup"+number.ToString()+".json";
	}

	bool Commit()
	{
		int newest;
		int oldest = 2147483647;
		int retire = -1;
		int free = -1;
		int count;
		for (int i=0; i<6; i++)
		{
			if (!FileIO.FileExists(Slot(i)))
			{
				free = i;
				continue;
			}
			FCR_Snapshot previous = FCR_Snapshot.Load(Slot(i));
			if (!previous) return false;
			newest = Math.Max(newest,previous.serial);
			if (previous.serial<oldest)
			{
				oldest = previous.serial;
				retire = i;
			}
			count++;
		}
		source.serial = newest+1;
		source.step = target;
		if (!source.Matches(paths)) return false;
		if (!source.Save(journal))
		{
			error = "Cannot verify migration journal "+journal;
			return false;
		}
		if (!source.Matches(paths))
		{
			FileIO.DeleteFile(journal);
			return false;
		}
		bool success = true;
		foreach (int index, string path : paths)
		{
			if (source.present[index] && output[index]==source.contents[index]) continue;
			bool written = FCR_Snapshot.Put(path,output[index]);
#ifdef WORKBENCH
			if (failAfter==index) written = false;
#endif
			if (!written)
			{
				error = "Cannot verify "+path;
				success = false;
				break;
			}
		}
		if (count==6)
		{
			// A previous verified commit was interrupted during pruning.
			free = retire;
			oldest = 2147483647;
			for (int slot=0; slot<6; slot++)
			{
				if (slot==free) continue;
				FCR_Snapshot candidate = FCR_Snapshot.Load(Slot(slot));
				if (!candidate)
				{
					success = false;
					break;
				}
				if (candidate.serial<oldest)
				{
					retire = slot;
					oldest = candidate.serial;
				}
			}
		}
		if (success && source.Save(Slot(free)) && FileIO.DeleteFile(journal))
		{
			if (count>=5 && !FileIO.DeleteFile(Slot(retire))) Print("FCR backup pruning failed",LogLevel.WARNING);
			Print("FCR migration verified step "+target.ToString());
			return Inspect();
		}
		if (source.Restore(paths) && FileIO.DeleteFile(journal))
		{
			if (success && FileIO.FileExists(Slot(free))) FileIO.DeleteFile(Slot(free));
		}
		else Print("FCR restore failed. Preserve the profile and recovery journal "+journal,LogLevel.ERROR);
		return false;
	}

	bool Run(FCR_State live, bool admin)
	{
		if (!Inspect()) return false;
		output.Copy(source.contents);
		bool regenerate;
		foreach (int index, string path : paths)
		{
			FCR_State probe = new FCR_State();
			bool bad = versions[index]<0 || !Decode(index,output[index],probe);
			repair.Insert(bad);
			if (!bad) continue;
			regenerate = true;
			output[index] = DefaultFile(index);
		}
		if (live && !admin)
		{
			FCR_State next = new FCR_State();
			if (!Decode(0,output[0],next)) return false;
			if (FCR_Roles.RequiresAdminReload(live,next))
			{
				denied = true;
				return false;
			}
		}
		if (!Validate()) return false;
		if (regenerate)
		{
			foreach (int j, bool replace : repair)
			{
				if (!replace) continue;
				string file = paths[j];
				if (source.present[j])
				{
					int suffix;
					while (FileIO.FileExists(file+".corrupt."+suffix.ToString())) suffix++;
					if (!FCR_Snapshot.Put(file+".corrupt."+suffix.ToString(),source.contents[j])) return false;
				}
				Print("FCR creating defaults for "+file,LogLevel.WARNING);
			}
			if (source.present[0] && !repair[0] && !source.present[2] && !FileIO.FileExists(paths[0]+".original"))
				if (!FCR_Snapshot.Put(paths[0]+".original",source.contents[0])) return false;
			if (!Commit()) return false;
		}
		for (target=1; target<=FCR_Registry.LATEST; target++)
		{
			if (!versions.Contains(target-1)) continue;
			if (!FCR_Registry.Run(target,this)) return false;
			foreach (int k, string name : paths)
			{
				if (Eligible(k)) output[k] = Stamp(output[k]);
				else if (output[k]!=source.contents[k]) return false;
				if (Version(output[k],name)!=Math.Max(target,versions[k])) return false;
			}
			if (!Validate() || !Commit()) return false;
		}
		return true;
	}
}
