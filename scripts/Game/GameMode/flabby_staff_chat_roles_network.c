modded class SCR_PlayerController
{
	protected string m_FCR_Incoming;

	void FCR_Request(string action, int revision = 0, string edits = "")
	{
		if (Replication.IsServer()) FCR_Handle(action, revision, edits);
		else Rpc(RpcAsk_FCR, action, revision, edits);
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RpcAsk_FCR(string action, int revision, string edits)
	{
		FCR_Handle(action, revision, edits);
	}

	protected void FCR_Handle(string action, int revision, string edits)
	{
		bool admin;
		flabby_StaffChatRolesGameModeComponent gm = flabby_StaffChatRolesGameModeComponent.Get();
		if (action == "access")
		{
			if (gm && gm.Allowed(GetPlayerId(), admin)) FCR_Reply("available", "");
			return;
		}
		if (!gm || !gm.Allowed(GetPlayerId(), admin))
		{
			FCR_Reply("denied", "");
			return;
		}
		if (action == "history")
		{
			if (revision < 0 || revision > 1000000 || edits.Length() > 64) return;
			FCR_State page = new FCR_State();
			page.names.Insert(edits);
			page.revision = revision;
			array<ref FCR_Record> events = gm.store.active.archive.events;
			int skip = revision * 6;
			for (int i = events.Count()-1; i >= 0; i--)
			{
				if (events[i].subject != edits) continue;
				if (skip > 0)
				{
					skip--;
					continue;
				}
				page.archive.events.Insert(events[i]);
				if (page.archive.events.Count() == 7) break;
			}
			FCR_Stream(action,page.FCR_Pack());
			return;
		}
		string problem;
		if (action == "apply")
		{
			JsonLoadContext reader = new JsonLoadContext();
			array<ref FCR_Edit> batch = {};
			if (edits.Length() > 24000 || !reader.LoadFromString(edits) || !reader.ReadValue("edits", batch)) problem = "Invalid draft";
			else problem = gm.Apply(batch, revision, admin,gm.Actor(GetPlayerId()));
		}
		else if (action == "reload") problem = gm.Reload(admin,gm.Actor(GetPlayerId()));
		else if (action != "open" && action != "refresh") return;
		if (!problem.IsEmpty()) FCR_Reply("error", problem);
		else FCR_Send(action);
	}

	void FCR_Send(string action)
	{
		bool admin;
		flabby_StaffChatRolesGameModeComponent gm = flabby_StaffChatRolesGameModeComponent.Get();
		if (!Replication.IsServer() || !gm || !gm.Allowed(GetPlayerId(), admin)) return;
		FCR_State s = new FCR_State();
		s.config = gm.store.active.config;
		s.revision = gm.store.active.revision;
		s.admin = admin;
		if (admin) s.managers.Copy(gm.store.active.managers);
		gm.Roster(s);
		s.archive.profiles = gm.store.active.archive.profiles;
		// One latest assignment event per profile and a creation record per role.
		set<string> seen = new set<string>();
		array<ref FCR_Record> records = gm.store.active.archive.events;
		for (int i = records.Count()-1; i >= 0; i--)
		{
			FCR_Record item = records[i];
			if (seen.Contains(item.subject)) continue;
			if (item.subject.StartsWith("role-"))
			{
				if (!item.detail.StartsWith("Created ") || !s.ById(item.subject.Substring(5,item.subject.Length()-5).ToInt())) continue;
			}
			seen.Insert(item.subject);
			s.archive.events.Insert(item);
		}
		FCR_Stream(action,s.FCR_Pack());
	}

	protected void FCR_Stream(string action, string data)
	{
		FCR_Reply("start", "");
		for (int pos = 0; pos < data.Length(); pos += 4000)
			FCR_Reply("part", data.Substring(pos, Math.Min(4000, data.Length() - pos)));
		FCR_Reply(action, "");
	}

	protected void FCR_Reply(string action, string data)
	{
		if (GetGame().GetPlayerController() == this) RpcDo_FCR(action, data);
		else Rpc(RpcDo_FCR, action, data);
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_FCR(string action, string data)
	{
		if (action == "available")
		{
			if (FCR_Launcher.entry) FCR_Launcher.entry.SetVisible(true);
			return;
		}
		if (action == "start") m_FCR_Incoming = "";
		else if (action == "part") m_FCR_Incoming += data;
		else
		{
			FCR_Menu.Receive(action, data, m_FCR_Incoming);
			m_FCR_Incoming = "";
		}
	}
}
