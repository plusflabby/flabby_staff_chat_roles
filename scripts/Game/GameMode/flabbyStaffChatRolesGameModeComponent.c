class flabby_StaffChatRolesGameModeComponentClass : ScriptComponentClass {}
class flabby_StaffChatRolesGameModeComponent : ScriptComponent
{
	[RplProp()]
	protected ref array<ref array<string>> m_Public = {};
	ref FCR_Store store;

	static flabby_StaffChatRolesGameModeComponent Get()
	{
		if (!GetGame().GetGameMode()) return null;
		return flabby_StaffChatRolesGameModeComponent.Cast(GetGame().GetGameMode().FindComponent(flabby_StaffChatRolesGameModeComponent));
	}

	protected override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		SetEventMask(owner, EntityEvent.INIT);
	}

	protected override void EOnInit(IEntity owner)
	{
		if (!Replication.IsServer()) return;
		store = new FCR_Store();
		store.Init();
		SCR_BaseGameMode gm = SCR_BaseGameMode.Cast(owner);
		if (!gm) return;
		gm.GetOnPlayerAuditSuccess().Insert(Joined);
		gm.GetOnPlayerDisconnected().Insert(Left);
		GetGame().GetCallqueue().CallLater(CheckRoster, 500, true);
	}

	// Local hosts can report a temporary, valid-looking ID even after audit.
	// Compare live identities, not just player counts or the shape of the ID.
	protected ref map<int, string> m_Roster = new map<int, string>();

	protected void CheckRoster()
	{
		if (!store || !store.active) return;
		PlayerManager pm = GetGame().GetPlayerManager();
		array<int> ids = {};
		pm.GetPlayers(ids);
		bool changed = ids.Count() != m_Roster.Count();
		foreach (int id : ids)
		{
			string key = SCR_PlayerIdentityUtils.GetPlayerIdentityId(id) + "|" + pm.GetPlayerName(id);
			if (m_Roster.Get(id) != key)
			{
				m_Roster.Set(id, key);
				changed = true;
			}
		}
		if (!changed) return;
		for (int i = m_Roster.Count() - 1; i >= 0; i--)
		{
			if (!ids.Contains(m_Roster.GetKey(i))) m_Roster.Remove(m_Roster.GetKey(i));
		}
		SyncNames();
	}

	void ~flabby_StaffChatRolesGameModeComponent()
	{
		if (GetGame() && GetGame().GetCallqueue()) GetGame().GetCallqueue().Remove(CheckRoster);
	}

	void Joined(int id)
	{
		SyncNames();
	}

	string Actor(int id)
	{
		return GetGame().GetPlayerManager().GetPlayerName(id)+" ["+SCR_PlayerIdentityUtils.GetPlayerIdentityId(id)+"]";
	}

	void Left(int id, KickCauseCode cause, int timeout)
	{
		if (store && store.active && m_Roster.Contains(id))
		{
			array<string> parts = {};
			m_Roster.Get(id).Split("|",parts,false);
			m_Roster.Remove(id);
			if (parts.Count() && store.active.archive.FindProfile(parts[0]))
			{
				FCR_State snapshot = FCR_State.FCR_Parse(store.active.FCR_Pack());
				snapshot.archive.FindProfile(parts[0]).lastSeen = System.GetUnixTime();
				string issue = store.Commit(snapshot,"Server",true);
				if (!issue.IsEmpty()) Print(issue,LogLevel.WARNING);
			}
		}
		Publish(id);
	}

	void Roster(FCR_State state)
	{
		PlayerManager pm = GetGame().GetPlayerManager();
		array<int> ids = {};
		pm.GetPlayers(ids);
		foreach (int i : ids)
		{
			string uid = SCR_PlayerIdentityUtils.GetPlayerIdentityId(i);
			if (uid.IsEmpty()) continue;
			state.online.Insert(uid);
			state.names.Insert(pm.GetPlayerName(i));
		}
	}

	bool Capture(FCR_State s)
	{
		bool changed;
		PlayerManager pm = GetGame().GetPlayerManager();
		array<int> ids = {};
		pm.GetPlayers(ids);
		foreach (int i : ids)
		{
			flabbyStaffChatRolesConfigPlayer p = s.Player(SCR_PlayerIdentityUtils.GetPlayerIdentityId(i));
			string name = pm.GetPlayerName(i);
			string uid = SCR_PlayerIdentityUtils.GetPlayerIdentityId(i);
			FCR_Visit v = s.archive.FindProfile(uid);
			if (!v && p && !p.m_aRoles.IsEmpty()) v = s.archive.Ensure(uid,name);
			if (v && !name.IsEmpty())
			{
				v.display = name;
				if (!v.firstSeen) v.firstSeen = System.GetUnixTime();
				v.lastSeen = System.GetUnixTime();
				changed = true;
			}
			if (!p || name.IsEmpty() || name == p.m_sName) continue;
			if (!p.m_sName.IsEmpty() && !s.config.m_bUpdatePlayerNamesOnConnections) continue;
			p.m_sName = name;
			changed = true;
		}
		return changed;
	}

	void SyncNames()
	{
		if (!store || !store.active) return;
		FCR_State next = FCR_State.FCR_Parse(store.active.FCR_Pack());
		if (next && Capture(next))
		{
			string error = store.Commit(next,"Server",true);
			if (!error.IsEmpty()) Print(error, LogLevel.WARNING);
		}
		Publish();
	}

	void Publish(int skip = -1)
	{
		if (!store || !store.active) return;
		FCR_State s = store.active;
		PlayerManager pm = GetGame().GetPlayerManager();
		array<int> ids = {};
		pm.GetPlayers(ids);
		m_Public.Clear();
		foreach (int i : ids)
		{
			if (i == skip) continue;
			flabbyStaffChatRolesConfigPlayer p = s.Player(SCR_PlayerIdentityUtils.GetPlayerIdentityId(i));
			if (!p || p.m_aRoles.IsEmpty()) continue;
			if (s.config.m_bRequireNameAndGuidMatch && p.m_sName != pm.GetPlayerName(i)) continue;
			array<string> roles = s.Ordered(p);
			if (roles.IsEmpty()) continue;
			m_Public.Insert({i.ToString(), string.Join(" | ", roles, true), s.Role(roles[0]).m_sColor});
		}
		Replication.BumpMe();
	}

	void Decorate(int id, TextWidget label)
	{
		foreach (array<string> row : m_Public)
		{
			if (row[0] != id.ToString()) continue;
			label.SetText("[ " + row[1] + " ] | " + label.GetText());
			if (!row[2].IsEmpty()) label.SetColor(FCR_Color.Read(row[2]));
			return;
		}
	}

	bool Allowed(int id, out bool admin)
	{
		admin = GetGame().GetPlayerManager().HasPlayerRole(id, EPlayerRole.ADMINISTRATOR);
		if (!store || !store.active || store.blocked) return false;
		return admin || store.active.managers.Contains(SCR_PlayerIdentityUtils.GetPlayerIdentityId(id));
	}

	string Apply(array<ref FCR_Edit> edits, int revision, bool admin, string actor)
	{
		if (!store || !store.active || !edits || edits.IsEmpty() || edits.Count() > 128) return "Invalid batch";
		if (revision != store.active.revision) return "Configuration changed. Review edits and refresh.";
		FCR_State next = FCR_State.FCR_Parse(store.active.FCR_Pack());
		if (!next) return "Cannot read state";
		foreach (FCR_Edit edit : edits)
		{
			if (!edit) return "Invalid edit";
			string problem = edit.Execute(next, admin);
			if (!problem.IsEmpty()) return problem;
		}
		Capture(next);
		string error = store.Commit(next,actor);
		if (error.IsEmpty()) Publish();
		return error;
	}

	string Reload(bool admin, string actor)
	{
		string error = store.Reload(admin,actor);
		if (error.IsEmpty()) SyncNames();
		else if (store.blocked)
		{
			m_Public.Clear();
			Replication.BumpMe();
		}
		return error;
	}
}
