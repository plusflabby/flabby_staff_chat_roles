class flabbyStaffChatRolesConfigFile : JsonApiStruct
{
	bool m_bUpdatePlayerNamesOnConnections;
	bool m_bRequireNameAndGuidMatch;
	protected ref array<ref flabbyStaffChatRolesConfigRole> m_aRoles;
	protected ref array<ref flabbyStaffChatRolesConfigPlayer> m_aPlayers;

	ref array<ref flabbyStaffChatRolesConfigPlayer> GetPlayers()
	{
		return m_aPlayers;
	}

	ref array<ref flabbyStaffChatRolesConfigRole> GetRoles()
	{
		return m_aRoles;
	}

	void AddPlayer(notnull flabbyStaffChatRolesConfigPlayer pPlayer)
	{
		m_aPlayers.Insert(pPlayer);
	}
	void RemovePlayer(notnull flabbyStaffChatRolesConfigPlayer pPlayer)
	{
		m_aPlayers.RemoveItem(pPlayer);
	}
	void ClearPlayers()
	{
		m_aPlayers.Clear();
	}

	void AddRole(notnull flabbyStaffChatRolesConfigRole pRole)
	{
		m_aRoles.Insert(pRole);
	}
	void RemoveRole(notnull flabbyStaffChatRolesConfigRole pRole)
	{
		m_aRoles.RemoveItem(pRole);
	}
	void ClearRoles()
	{
		m_aRoles.Clear();
	}

	void flabbyStaffChatRolesConfigFile()
	{
		m_bUpdatePlayerNamesOnConnections = false;
		m_bRequireNameAndGuidMatch = false;
		m_aPlayers = new array<ref flabbyStaffChatRolesConfigPlayer>();
		m_aRoles = new array<ref flabbyStaffChatRolesConfigRole>();
		RegV("m_bUpdatePlayerNamesOnConnections");
		RegV("m_bRequireNameAndGuidMatch");
		RegV("m_aRoles");
		RegV("m_aPlayers");
	}
}

class flabbyStaffChatRolesConfigPlayer : JsonApiStruct
{
	string m_sBohemiaIdentifier;
	string m_sName;
	ref array<string> m_aRoles;

	void flabbyStaffChatRolesConfigPlayer()
	{
		m_aRoles = new array<string>();
		RegV("m_sBohemiaIdentifier");
		RegV("m_sName");
		RegV("m_aRoles");
	}

}

class flabbyStaffChatRolesConfigRole : JsonApiStruct
{
	string m_sName;
	string m_sColor;
	int m_iPriority, roleId;

	void flabbyStaffChatRolesConfigRole()
	{
		RegV("m_sName");
		RegV("m_sColor");
		RegV("m_iPriority");
		RegV("roleId");
	}
}

// Owner-only editing snapshot. Never replicate this as a game mode property.
class FCR_State : JsonApiStruct
{
	ref flabbyStaffChatRolesConfigFile config = new flabbyStaffChatRolesConfigFile();
	ref array<string> managers = {};
	ref array<string> online = {};
	ref array<string> names = {};
	int revision;
	bool admin;
	ref FCR_Archive archive = new FCR_Archive();

	flabbyStaffChatRolesConfigRole ById(int id)
	{
		foreach (flabbyStaffChatRolesConfigRole r : config.GetRoles())
			if (r.roleId == id) return r;
		return null;
	}

	string Display(string id)
	{
		int i = online.Find(id);
		if (i >= 0) return names[i];
		FCR_Visit v = archive.FindProfile(id);
		if (v && !v.display.IsEmpty()) return v.display;
		return id;
	}

	void FCR_State()
	{
		RegV("config");
		RegV("managers");
		RegV("online");
		RegV("names");
		RegV("revision");
		RegV("admin");
		RegV("archive");
	}

	string FCR_Pack()
	{
		JsonSaveContext w = new JsonSaveContext();
		FCR_State snapshot = this;
		w.WriteValue("state", snapshot);
		return w.SaveToString();
	}

	static FCR_State FCR_Parse(string data)
	{
		JsonLoadContext r = new JsonLoadContext();
		FCR_State value;
		if (!r.LoadFromString(data) || !r.ReadValue("state", value)) return null;
		return value;
	}

	flabbyStaffChatRolesConfigRole Role(string name)
	{
		foreach (flabbyStaffChatRolesConfigRole role : config.GetRoles())
			if (role && role.m_sName == name) return role;
		return null;
	}

	flabbyStaffChatRolesConfigPlayer Player(string id)
	{
		foreach (flabbyStaffChatRolesConfigPlayer player : config.GetPlayers())
			if (player && player.m_sBohemiaIdentifier == id) return player;
		return null;
	}

	int Impact(string name)
	{
		int count;
		foreach (flabbyStaffChatRolesConfigPlayer p : config.GetPlayers())
			if (p.m_aRoles.Contains(name)) count++;
		return count;
	}

	array<string> Ordered(flabbyStaffChatRolesConfigPlayer p)
	{
		array<string> result = {};
		foreach (string name : p.m_aRoles)
		{
			flabbyStaffChatRolesConfigRole role = Role(name);
			if (!role) continue;
			int i;
			while (i < result.Count() && Role(result[i]).m_iPriority >= role.m_iPriority) i++;
			result.InsertAt(name, i);
		}
		return result;
	}
}
