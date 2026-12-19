#ifdef WORKBENCH
modded class ArmaReforgerScripted
{
	void ArmaReforgerScripted()
	{
		if (System.IsCLIParam("FCRTest")) FCR_Check();
	}

	void FCR_MigrationChecks(FCR_Store store)
	{
		string raw = "{\n \"configVersion\": 0,\n \"pConfig\":{\"m_aRoles\":[],\"m_aPlayers\":[]}\n}";
		FCR_Batch b = new FCR_Batch();
		b.paths = {store.DATA,store.ACCESS,store.HistoryPath()};
		if (!b.Recover(store.JOURNAL)) return;
		if (!FileIO.FileExists(store.DATA+".corrupt.0")) return;
		FCR_State protectedState = new FCR_State();
		if (!FCR_Edit.Make("role","","MOD","","0").Execute(protectedState,true).IsEmpty()) return;
		FCR_Batch denied = new FCR_Batch();
		denied.paths.Copy(b.paths);
		if (!b.Inspect() || denied.Run(protectedState,false) || !denied.denied || !b.source.Matches(b.paths)) return;
		Print("FCR TEST manager clear denied PASS");
		string access;
		if (!FCR_Snapshot.ReadText(store.ACCESS,access)) return;
		for (int pass=0; pass<6; pass++)
		{
			if (!FCR_Snapshot.Put(store.DATA,raw)) return;
			store.Init();
			if (!store.active || !b.Inspect() || b.versions[0]!=FCR_Registry.LATEST || b.source.contents[1]!=access) return;
		}
		int count;
		for (int slot=0; slot<6; slot++)
		{
			if (!FileIO.FileExists(b.Slot(slot))) continue;
			FCR_Snapshot saved = FCR_Snapshot.Load(b.Slot(slot));
			if (!saved || saved.serial<6 || saved.serial>10 || saved.contents[0]!=raw) return;
			count++;
		}
		if (count!=5) return;
		store.Init();
		if (!store.active || !b.source.Matches(b.paths)) return;
		Print("FCR TEST mixed versions and rotation PASS");

		if (!FCR_Snapshot.Put(store.DATA,raw) || !b.Inspect()) return;
		FCR_Snapshot original = b.source;
		b.failAfter = 0;
		if (b.Run(null,true) || !original.Matches(b.paths) || FileIO.FileExists(b.journal)) return;
		original.serial = 11;
		original.step = 1;
		if (!original.Save(b.journal) || !FileIO.DeleteFile(store.DATA)) return;
		store.Init();
		if (!store.active || !b.Inspect() || b.versions[0]!=FCR_Registry.LATEST || FileIO.FileExists(b.journal)) return;
		Print("FCR TEST step rollback and interrupted recovery PASS");

		if (!FCR_Snapshot.Put(store.DATA,"{\"configVersion\":9999}") || !FileIO.DeleteFile(store.ACCESS) || !original.Save(b.journal)) return;
		if (store.Reload(true).IsEmpty() || !store.blocked || store.active || FileIO.FileExists(store.ACCESS) || !FileIO.FileExists(b.journal)) return;
		string current;
		if (!FCR_Snapshot.ReadText(store.DATA,current) || current!="{\"configVersion\":9999}") return;
		Print("FCR TEST downgrade guard PASS");
		if (!FileIO.DeleteFile(b.journal) || !FileIO.DeleteFile(store.DATA) || !FileIO.DeleteFile(store.HistoryPath())) return;
		store.Init();
		if (!store.active || !b.Inspect() || b.versions.Contains(0) || b.versions.Contains(-1)) return;
		Print("FCR TEST fresh install PASS");
		for (int k=0; k<6; k++)
			if (FileIO.FileExists(b.Slot(k))) FileIO.DeleteFile(b.Slot(k));
		FileIO.DeleteFile(store.DATA+".corrupt.0");
	}

	void FCR_Check()
	{
		Print("FCR TEST begin");
		FCR_State s = new FCR_State();
		string id = "aaaaaaaa-aaaa-aaaa-aaaa-aaaaaaaaaaaa";
		array<ref FCR_Edit> changes = {
			FCR_Edit.Make("role","","MOD","255 50 0 255","0"),
			FCR_Edit.Make("role","","ADMIN","","0"),
			FCR_Edit.Make("assign",id,"MOD"),
			FCR_Edit.Make("assign",id,"ADMIN"),
			FCR_Edit.Make("rename","MOD","STAFF")
		};
		JsonSaveContext w = new JsonSaveContext();
		w.WriteValue("edits",changes);
		JsonLoadContext r = new JsonLoadContext();
		array<ref FCR_Edit> edits = {};
		if (!r.LoadFromString(w.SaveToString()) || !r.ReadValue("edits",edits) || edits.Count()!=5) return;
		foreach (FCR_Edit e : edits)
		{
			string error = e.Execute(s,false);
			if (!error.IsEmpty())
			{
				Print(error);
				return;
			}
		}

		FCR_State copy = FCR_State.FCR_Parse(s.FCR_Pack());
		if (!FCR_Roles.Valid(copy) || !copy.Player(id) || copy.Ordered(copy.Player(id))[0] != "STAFF") return;
		copy.Role("ADMIN").m_iPriority = 100;
		if (copy.Ordered(copy.Player(id))[0] != "ADMIN" || copy.Player(id).m_aRoles[0] != "STAFF") return;
		if (FCR_Edit.Make("clearRoles").Execute(copy,false).IsEmpty()) return;
		if (FCR_Edit.Make("allow",id).Execute(copy,false).IsEmpty()) return;
		if (!FCR_Edit.Make("delete","ADMIN").Execute(copy,false).IsEmpty() || copy.Player(id).m_aRoles.Count()!=1) return;
		if (FCR_Color.Valid("255 0 256 255") || FCR_Color.Valid("1 x 3 4")) return;
		if (FCR_Edit.Make("clearPlayers").Execute(copy,false).IsEmpty()) return;
		if (FCR_Edit.Make("rename","STAFF","bad|name").Execute(copy,false).IsEmpty()) return;
		Print("FCR TEST data PASS");
		FCR_Review journal = new FCR_Review();
		journal.original = s.FCR_Pack();
		array<ref FCR_Edit> staged = {
			FCR_Edit.Make("role","","SUPPORT","","12"),
			FCR_Edit.Make("assign",id,"SUPPORT"),
			FCR_Edit.Make("role","SUPPORT","SUPPORT","120 60 55 255","55"),
			FCR_Edit.Make("role","ADMIN","CAPTAIN","","1")
		};
		FCR_State all = journal.Replay(staged,-1,true);
		if (!all.Role("SUPPORT") || !all.Role("CAPTAIN") || journal.affected.Count()!=1) return;
		FCR_State reduced = journal.Replay(staged,0,false);
		if (journal.remove.Count()!=3 || reduced.Role("SUPPORT") || !reduced.Role("CAPTAIN")) return;
		if (FCR_Review.Date(1709164800)!="2024-02-29 00:00") return;
		Print("FCR TEST smart undo and UTC PASS");
		FCR_Store store = new FCR_Store();
		string stem = "$profile:FCR_test_" + Math.RandomInt(0,100000000).ToString();
		if (!FileIO.MakeDirectory(stem)) return;
		stem += "/profile";
		store.DATA = stem + "_data.json";
		store.ACCESS = stem + "_ids.json";
		store.JOURNAL = stem + "_journal.json";
		if (FileIO.FileExists(store.DATA) || FileIO.FileExists(store.ACCESS) || FileIO.FileExists(store.JOURNAL)) return;
		FileHandle legacy = FileIO.OpenFile(store.DATA, FileMode.WRITE);
		if (!legacy) return;
		legacy.WriteLine("{\"pConfig\":{\"m_aRoles\":[{\"m_sName\":\"MOD\",\"m_sColor\":\"\"}],\"m_aPlayers\":[]}}");
		legacy.Close();
		store.Init();
		if (!store.active || !store.active.Role("MOD") || store.active.Role("MOD").m_iPriority != 0) return;
		JsonLoadContext versionCheck = new JsonLoadContext();
		int version;
		if (!versionCheck.LoadFromFile(store.DATA) || !versionCheck.ReadValue("configVersion",version) || version != FCR_Registry.LATEST) return;
		Print("FCR TEST legacy PASS");
		s.managers.Insert(id);
		string result = store.Commit(s);
		if (!result.IsEmpty())
		{
			Print("FCR TEST failure " + result);
			return;
		}
		if (store.Commit(copy).IsEmpty()) return;
		Print("FCR TEST stale PASS");
		FCR_State empty = FCR_State.FCR_Parse(store.active.FCR_Pack());
		empty.Player(id).m_aRoles.Clear();
		JsonSaveContext edited = new JsonSaveContext();
		if (!edited.WriteValue("pConfig",empty.config) || !edited.SaveToFile(store.DATA)) return;
		array<string> paths = {store.DATA,store.ACCESS,store.HistoryPath()};
		FCR_Snapshot before = new FCR_Snapshot();
		if (!before.Capture(paths)) return;
		if (store.Reload(false,"Manager")!="Administrator required" || !before.Matches(paths)) return;
		if (store.blocked || store.active.Player(id).m_aRoles.Count()!=2) return;
		JsonSaveContext currentFile = new JsonSaveContext();
		if (!currentFile.WriteValue("configVersion",FCR_Registry.LATEST) || !currentFile.WriteValue("pConfig",empty.config) || !currentFile.SaveToFile(store.DATA)) return;
		if (store.Reload(false,"Manager")!="Administrator required") return;
		if (!store.Reload(true,"Admin").IsEmpty() || !store.active.Player(id).m_aRoles.IsEmpty()) return;
		s.revision = store.active.revision;
		if (!store.Commit(s).IsEmpty() || !store.Reload(false,"Manager").IsEmpty()) return;
		Print("FCR TEST retained player reload permissions PASS");
		// Simulate a hand edit to a pretty-printed profile, preserving role IDs.
		FileHandle input = FileIO.OpenFile(store.DATA,FileMode.READ);
		if (!input) return;
		string line;
		array<string> lines = {};
		while (input.ReadLine(line) > 0) lines.Insert(line);
		input.Close();
		if (lines.Count() < 8) return;
		FileHandle output = FileIO.OpenFile(store.DATA,FileMode.WRITE);
		if (!output) return;
		foreach (string field : lines)
		{
			field.Replace("255 50 0 255","72 123 165 211");
			output.WriteLine("  "+field);
		}
		output.Close();
		if (!store.Reload(true).IsEmpty()) return;
		store.Init();
		if (!store.active || store.active.Role("STAFF").m_sColor!="72 123 165 211") return;
		Print("FCR TEST formatted edit and reload PASS");
		store.Init();
		if (!store.active || !store.active.managers.Contains(id) || !store.active.Player(id)) return;
		JsonSaveContext backup = new JsonSaveContext();
		backup.WriteValue("previous",store.active);
		if (!backup.SaveToFile(store.JOURNAL) || !FileIO.DeleteFile(store.DATA)) return;
		store.Init();
		if (store.blocked || !store.active.Player(id) || !FileIO.FileExists(store.DATA)) return;
		FCR_State granted = store.active;
		if (!granted.archive.FindProfile(id) || granted.archive.events.Count()<3) return;
		int stable = granted.Role("ADMIN").roleId;
		FCR_State renamed = FCR_State.FCR_Parse(granted.FCR_Pack());
		FCR_Edit.Make("rename","ADMIN","CAPTAIN").Execute(renamed,true);
		if (!store.Commit(renamed,"Fixture").IsEmpty() || renamed.Role("CAPTAIN").roleId!=stable) return;
		FCR_State cleared = FCR_State.FCR_Parse(renamed.FCR_Pack());
		if (FCR_Edit.Make("forget",id).Execute(cleared,true).IsEmpty()) return;
		FCR_Edit.Make("clearRoles").Execute(cleared,true);
		if (!store.Commit(cleared,"RCON").IsEmpty()) return;
		store.Init();
		FCR_State former = FCR_State.FCR_Parse(store.active.FCR_Pack());
		if (!former.archive.FindProfile(id) || former.Player(id)) return;
		if (FCR_Edit.Make("forget",id).Execute(former,false).IsEmpty()) return;
		if (!FCR_Edit.Make("forget",id).Execute(former,true).IsEmpty()) return;
		if (!store.Commit(former,"Fixture").IsEmpty()) return;
		store.Init();
		if (store.active.archive.FindProfile(id)) return;
		foreach (FCR_Record record : store.active.archive.events)
			if (record.subject==id) return;
		Print("FCR TEST history retention and deletion PASS");
		FileHandle bad = FileIO.OpenFile(store.DATA, FileMode.WRITE);
		bad.WriteLine("{\"pConfig\":{}}");
		bad.Close();
		if (!store.Reload(true).IsEmpty() || !store.active.managers.Contains(id)) return;
		Print("FCR TEST invalid reload PASS");
		FCR_MigrationChecks(store);
		FileIO.DeleteFile(store.DATA);
		FileIO.DeleteFile(store.ACCESS);
		FileIO.DeleteFile(store.HistoryPath());
		FileIO.DeleteFile(store.DATA+".original");
		Print("FCR TEST recovery PASS");
		Resource layout = Resource.Load("{6B782E385D91CBA0}UI/layouts/StaffChatRoles/Management.layout");
		Resource setup = Resource.Load("{6B782E385D91CBA1}UI/layouts/StaffChatRoles/Setup.layout");
		if (!layout || !layout.IsValid() || !setup || !setup.IsValid()) return;
		Print("FCR TEST resources PASS");
		if (!GetWorkspace()) return;
		Widget root = GetWorkspace().CreateWidgets("{6B782E385D91CBA0}UI/layouts/StaffChatRoles/Management.layout");
		if (!root || !root.FindAnyWidget("Apply") || !root.FindAnyWidget("Slide3")) return;
		root.RemoveFromHierarchy();
		Print("FCR TEST layout PASS");
	}
}
#endif


#ifdef FCR_WIDGET_SMOKE
modded class ArmaReforgerScripted
{
	bool m_FCR_RanSmoke;
	override void OnUpdate(BaseWorld world, float timeslice)
	{
		super.OnUpdate(world,timeslice);
		if (m_FCR_RanSmoke || !System.IsCLIParam("FCRWidgetSmoke") || !GetWorkspace()) return;
		m_FCR_RanSmoke = true;
		Print("FCR smoke begin");
		FCR_State s = new FCR_State();
		s.admin = true;
		FCR_Menu.Receive("open","",s.FCR_Pack());
		FCR_Menu m = FCR_Menu.current;
		if (!m) return;
		for (int i = 0; i < 5; i++) m.SwitchTab(i);
		m.SwitchTab(1);
		m.Set("RoleName","Moderator");
		m.Set("Hex","#FF1122");
		m.UpdateColor("Hex");
		m.OnClick(m.W("Stage"),0,0,0);
		if (!m.state.Role("Moderator") || m.RGBA() != "255 17 34 255") return;
		m.SwitchTab(0);
		m.Set("UID","aaaaaaaa-aaaa-aaaa-aaaa-aaaaaaaaaaaa");
		m.OnClick(m.W("Assign"),0,0,0);
		if (m.pending.Count() != 2) return;
		m.SwitchTab(1);
		m.OnClick(m.W("Delete"),0,0,0);
		if (!m.W("Confirm").IsVisible() || m.state.Impact("Moderator") != 1) return;
		m.OnClick(m.W("Dismiss"),0,0,0);
		FCR_Menu.Receive("error","Configuration changed","");
		if (m.pending.Count() != 2) return;
		m.Close();
		Print("FCR smoke PASS");
	}
}
#endif
