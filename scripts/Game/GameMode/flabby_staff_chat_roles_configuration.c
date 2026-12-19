// Server-only repository. A verified journal records the previous snapshot until all files match.
class FCR_Store
{
	string DATA = "$profile:CustomColoredRoles_Config.json";
	string ACCESS = "$profile:StaffChatRoles_Managers.json";
	string JOURNAL = "$profile:StaffChatRoles_Pending.json";
	ref FCR_State active;
	bool blocked;

	string HistoryPath()
	{
		return DATA + ".history.json";
	}

	protected string Encode(FCR_State s)
	{
		JsonSaveContext w = new JsonSaveContext();
		w.WriteValue("pConfig", s.config);
		w.WriteValue("managers", s.managers);
		w.WriteValue("history", s.archive);
		return w.SaveToString();
	}

	protected FCR_State Read(bool access = true)
	{
		FCR_State s = new FCR_State();
		JsonLoadContext r = new JsonLoadContext();
		if (FileIO.FileExists(DATA))
		{
			if (!r.LoadFromFile(DATA) || !r.StartObject("pConfig")) return null;
			if (!r.DoesKeyExist("m_aRoles") || !r.DoesKeyExist("m_aPlayers")) return null;
			if (!r.EndObject() || !r.ReadValue("pConfig", s.config)) return null;
		}
		if (access && FileIO.FileExists(ACCESS))
		{
			JsonLoadContext a = new JsonLoadContext();
			if (!a.LoadFromFile(ACCESS) || !a.ReadValue("managers", s.managers)) return null;
		}
		if (FileIO.FileExists(HistoryPath()))
		{
			JsonLoadContext h = new JsonLoadContext();
			if (!h.LoadFromFile(HistoryPath()) || !h.ReadValue("history",s.archive)) return null;
		}
		if (!s.archive || !s.archive.profiles || !s.archive.events || !FCR_Roles.Valid(s)) return null;
		foreach (FCR_Visit profile : s.archive.profiles)
			if (!profile || !FCR_Edit.ValidUID(profile.uid)) return null;
		foreach (FCR_Record eventItem : s.archive.events)
			if (!eventItem) return null;
		s.archive.Identify(s);
		return s;
	}

	protected bool Write(FCR_State s, int version)
	{
		PrettyJsonSaveContext w = new PrettyJsonSaveContext();
		JsonSaveContext a = new JsonSaveContext();
		if (!w.WriteValue("configVersion",version) || !a.WriteValue("configVersion",version)) return false;
		if (!w.WriteValue("pConfig", s.config) || !a.WriteValue("managers", s.managers)) return false;
		JsonSaveContext h = new JsonSaveContext();
		if (!h.WriteValue("configVersion",version) || !h.WriteValue("history",s.archive) || !h.SaveToFile(HistoryPath())) return false;
		if (!w.SaveToFile(DATA) || !a.SaveToFile(ACCESS)) return false;
		FCR_State check = Read();
		return check && Encode(check) == Encode(s);
	}

	protected bool Restore()
	{
		JsonLoadContext r = new JsonLoadContext();
		FCR_State old;
		if (!r.LoadFromFile(JOURNAL) || !r.ReadValue("previous", old) || !FCR_Roles.Valid(old)) return false;
		int version;
		if (r.DoesKeyExist("configVersion") && !r.ReadValue("configVersion",version)) return false;
		return Write(old,version) && FileIO.DeleteFile(JOURNAL);
	}

	protected FCR_Batch Batch()
	{
		FCR_Batch batch = new FCR_Batch();
		batch.paths.Insert(DATA);
		batch.paths.Insert(ACCESS);
		batch.paths.Insert(HistoryPath());
		return batch;
	}

	protected string Prepare(bool admin)
	{
		FCR_Batch batch = Batch();
		if (batch.Recover(JOURNAL) && (!FileIO.FileExists(JOURNAL) || Restore()) && batch.Run(active,admin)) return "";
		if (batch.denied) return "Administrator required";
		blocked = true;
		active = null;
		Print("Staff Chat Roles disabled. Check recovery files. Step "+batch.target.ToString()+" "+batch.error,LogLevel.ERROR);
		return "Configuration migration or recovery failed";
	}

	void Init()
	{
		active = null;
		blocked = false;
		if (Prepare(true).IsEmpty()) active = Read();
		if (!active) blocked = true;
	}

	string Commit(FCR_State next, string actor = "Server", bool activity = false, bool reload = false)
	{
		if (active && next && next.revision != active.revision) return "Configuration changed. Refresh before saving.";
		if (blocked || !active || !FCR_Roles.Valid(next)) return "Invalid data or recovery required";
		FCR_Batch guard = Batch();
		if (!guard.Inspect() || FileIO.FileExists(JOURNAL) || FileIO.FileExists(JOURNAL+".migration.json")) return "Check files and reload before saving.";
		foreach (int v : guard.versions)
			if (v!=FCR_Registry.LATEST) return "Reload required";
		FCR_State disk = Read();
		if (!disk || (!reload && Encode(disk) != Encode(active))) return "Disk changed. Check files and reload before saving.";
		if (!activity) next.archive.Compare(active,next,actor);
		if (!guard.source.Matches(guard.paths)) return "Disk changed during save";
		JsonSaveContext backup = new JsonSaveContext();
		if (!backup.WriteValue("configVersion",FCR_Registry.LATEST) || !backup.WriteValue("previous", active) || !backup.SaveToFile(JOURNAL)) return "Cannot write backup";
		JsonLoadContext verify = new JsonLoadContext();
		FCR_State previous;
		if (!verify.LoadFromFile(JOURNAL) || !verify.ReadValue("previous", previous) || !previous || Encode(previous) != Encode(active))
		{
			blocked = true;
			return "Backup verification failed";
		}
		if (!Write(next,FCR_Registry.LATEST) || !FileIO.DeleteFile(JOURNAL))
		{
			blocked = !Restore();
			return "Save failed. Check server storage.";
		}
		next.revision = active.revision;
		if (!activity) next.revision++;
		active = next;
		return "";
	}

	string Reload(bool admin, string actor = "RCON")
	{
		if (blocked || !active) return "Profile unavailable";
		string result = Prepare(admin);
		if (!result.IsEmpty()) return result;
		FCR_State diskState = Read();
		if (!diskState) return "Invalid profile";
		if (diskState.managers.Count()!=active.managers.Count()) return "Manager file changed. Restart required.";
		foreach (int index, string uid : diskState.managers)
			if (uid!=active.managers[index]) return "Manager file changed. Restart required.";
		FCR_State next = diskState;
		if (!next) return "Invalid profile";
		if (!admin && FCR_Roles.RequiresAdminReload(active,next)) return "Administrator required";
		// A file reload starts from the current server revision, not a new draft.
		next.revision = active.revision;
		if (Encode(next)==Encode(active))
		{
			active.revision++;
			return "";
		}
		return Commit(next,"External file / reload by "+actor,false,true);
	}
}
