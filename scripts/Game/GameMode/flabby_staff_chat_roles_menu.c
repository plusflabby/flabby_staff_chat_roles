modded enum ChimeraMenuPreset
{
	FCR_Management
}

class FCR_Management : ChimeraMenuBase
{
	override void OnMenuClose()
	{
		if (FCR_Menu.current && FCR_Menu.current.dialog == this)
			FCR_Menu.current = null;
		super.OnMenuClose();
	}
}

class FCR_Menu : ScriptedWidgetEventHandler
{
	static ref FCR_Menu current;
	Widget root;
	MenuBase dialog;
	int sentAt;
	ref FCR_State state;
	ref array<ref FCR_Edit> pending = {};
	ref array<string> keys = {};
	ref array<string> labels = {};
	ref array<int> palette = {};
	int tab, page, roleIndex, review;
	int rows=13;
	int scroll;
	bool updating, busy;
	string selected, confirm;

	ref FCR_Review logbook = new FCR_Review();
	ref FCR_State historyPage;
	string sheet, subject, origin, returnName;
	int filterIndex, memberPage, sheetPage, depIndex;
	ref array<string> remembered = {"","","","",""};
	ref array<int> savedPage = {0,0,0,0,0};

	void Focus(string name)
	{
		Widget item = W(name);
		if (!item || !item.IsVisibleInHierarchy() || !item.IsEnabledInHierarchy()) item=W("Tab"+tab);
		GetGame().GetWorkspace().SetFocusedWidget(item);
	}

	void OpenSheet(string mode,string key="")
	{
		if (sheet.IsEmpty()) origin=FocusedName();
		sheet=mode;
		subject=key;
		sheetPage=0;
		if (sheet=="review") sheetPage=review/6;
		UpdateSheet();
		Focus("Return");
	}

	string FocusedName()
	{
		Widget focus=GetGame().GetWorkspace().GetFocusedWidget();
		if (focus) return focus.GetName();
		return "";
	}

	void UpdateSheet()
	{
		historyPage=null;
		Render();
		if (sheet=="history")
		{
			SCR_PlayerController pc=SCR_PlayerController.Cast(GetGame().GetPlayerController());
			if (pc) pc.FCR_Request("history",sheetPage,subject);
		}
	}

	void CloseSheet()
	{
		sheet="";
		Render();
		Focus(origin);
	}

	void RemoveEdits()
	{
		for (int i=logbook.remove.Count()-1;i>=0;i--) pending.RemoveOrdered(logbook.remove[i]);
		Rebuild();
	}

	void Rebuild()
	{
		state=logbook.Replay(pending,-1,true);
		review=Math.Clamp(review,0,Math.Max(0,pending.Count()-1));
		sheetPage=review/6;
		if (!state.Role(selected)) selected="";
		LoadRole(selected);
		Render();
		Focus("Return");
	}

	void DrawSheet()
	{
		bool edits=sheet=="review";
		W("SheetFrame").SetVisible(!sheet.IsEmpty());
		W("Prompt").SetVisible(!confirm.IsEmpty());
		W("Body").SetEnabled(sheet.IsEmpty() && confirm.IsEmpty());
		W("SheetFrame").SetEnabled(confirm.IsEmpty());
		bool group=confirm=="undo" && logbook.remove.Count()>1;
		W("DepPrev").SetVisible(group);
		W("DepNext").SetVisible(group);
		Label("Dependent","");
		if (group)
		{
			depIndex=Math.Clamp(depIndex,0,logbook.remove.Count()-1);
			Label("Dependent",string.Format("%1 / %2     %3",depIndex+1,logbook.remove.Count(),logbook.descriptions[logbook.remove[depIndex]]));
		}
		if (sheet.IsEmpty()) return;
		string title="Profile history";
		if (subject.StartsWith("role-")) title="Role history";
		string columns="DATE / UTC";
		Label("OldHeader","ACTION");
		Label("NewHeader","CHANGED BY");
		int count;
		if (historyPage) count=historyPage.archive.events.Count();
		if (edits)
		{
			title="Review changes";
			columns="CHANGE";
			Label("OldHeader","BEFORE");
			Label("NewHeader","AFTER");
			count=pending.Count()-sheetPage*6;
		}
		Label("SheetTitle",title);
		Label("Columns",columns);
		Label("SheetPage","Page "+(sheetPage+1));
		W("Earlier").SetEnabled(sheetPage>0);
		W("Later").SetEnabled(count>6);
		for (int i=0;i<6;i++)
		{
			string name="Change"+i;
			W(name).SetVisible(i<count);
			if (i>=count) continue;
			int idx=sheetPage*6+i;
			string label;
			if (edits)
			{
				label=logbook.descriptions[idx];
				Label("From"+i,logbook.before[idx]);
				Label("To"+i,logbook.after[idx]);
			}
			else
			{
				FCR_Record rec=historyPage.archive.events[i];
				label=FCR_Review.Date(rec.stamp);
				Label("From"+i,rec.detail);
				Label("To"+i,rec.actor);
			}
			Label(name+"Text",label);
			W(name).SetColor(Shade(edits && idx==review));
		}
		bool has=edits && !pending.IsEmpty();
		W("Save").SetVisible(has);
		W("Undo").SetVisible(has);
		W("Discard").SetVisible(has);
		Label("Affected","");
		Label("Before","");
		Label("After","");
		Label("DrawerHint","Back   /   Return to previous selection");
		if (count==0) Label("Affected","No records to display. Legacy dates and actors are unknown.");
		if (has)
		{
			Label("Affected",logbook.effects[review]);
			Label("Before","Before      "+logbook.before[review]);
			Label("After","After          "+logbook.after[review]);
			Label("DrawerHint",notice);
		}
	}

	Color Legible(Color input)
	{
		// Keep the live preview exact. Very dark roles need lighter labels on graphite.
		if (input.R()*0.21+input.G()*0.72+input.B()*0.07 < 0.30 || input.A()<0.65)
			return Color.FromRGBA(202,218,225,255);
		return input;
	}

	Color Shade(bool active)
	{
		if (active) return Color.FromRGBA(61,42,19,255);
		return Color.FromRGBA(12,19,23,255);
	}

	bool SheetClick(string n)
	{
		if (n=="Return") CloseSheet();
		else if (n=="Earlier" || n=="Later")
		{
			if (n=="Earlier") sheetPage--;
			else sheetPage++;
			if (sheet=="review") review=sheetPage*6;
			UpdateSheet();
			Focus("Return");
		}
		else if (n.StartsWith("Change"))
		{
			int ix=n.Substring(6,1).ToInt();
			if (sheet=="review") review=sheetPage*6+ix;
			DrawSheet();
			if (sheet=="history" && historyPage && ix<historyPage.archive.events.Count())
			{
				FCR_Record rec=historyPage.archive.events[ix];
				Label("Before",rec.detail);
				Label("After",rec.actor);
			}
		}
		else if (n=="Save") Request("apply");
		else if (n=="Discard") Ask("discard","Discard all staged changes?");
		else if (n=="Undo")
		{
			logbook.Replay(pending,review,false);
			if (logbook.remove.Count()>1) Ask("undo","Undo this change and the dependent edits listed below?");
			else RemoveEdits();
		}
		return true;
	}

	void DrawData()
	{
		bool directory=tab==0 || tab==1 || tab==3;
		W("Directory").SetVisible(directory);
		W("Rules").SetVisible(tab==2);
		W("SystemActions").SetVisible(tab==4);
		W("Danger").SetVisible(state.admin);
		W("KeepHistory").SetVisible(state.admin);
		string access="MANAGER";
		if (state.admin) access="ADMINISTRATOR";
		Label("Account",access);
		Label("Revision","CONNECTED      /      REVISION  "+state.revision);
		string stats=string.Format("Pending changes   %1      /      Affected players   %2",pending.Count(),logbook.affected.Count());
		if (logbook.stale) stats+="    /    Refresh required";
		Label("Counts",stats);
		Label("PolicyResult","Name differs   /   ID matches");
		Label("Explanation","The saved name stays unchanged.");
		Label("SampleChat","[ MOD ]   Morgan_2: Radio check.");
		if (state.config.m_bUpdatePlayerNamesOnConnections) Label("Explanation","The saved name updates to Morgan_2.");
		else if (state.config.m_bRequireNameAndGuidMatch) Label("SampleChat","Morgan_2: Radio check.");
		string uid=Read("UID");
		FCR_Visit v=state.archive.FindProfile(uid);
		flabbyStaffChatRolesConfigPlayer player=state.Player(uid);
		W("Forget").SetVisible(state.admin && v && (!player || player.m_aRoles.IsEmpty()));
		W("ProfileHistory").SetEnabled(v!=null);
		Label("Visit","First recorded   Unknown       /       Last seen   Unknown");
		if (v) Label("Visit","First recorded   "+FCR_Review.Date(v.firstSeen)+"     /     Last seen   "+FCR_Review.Date(v.lastSeen)+" UTC");
		Label("Recent","No recorded changes.");
		foreach (FCR_Record recent : state.archive.events)
			if (recent.subject==uid) Label("Recent",FCR_Review.Date(recent.stamp)+"   "+recent.detail+"   /   "+recent.actor);
		string manager=Read("Manager");
		Label("ManagerName","Manager access");
		if (!manager.IsEmpty()) Label("ManagerName",state.Display(manager));
		Label("ManagerState","No allowlist entry");
		if (state.managers.Contains(manager)) Label("ManagerState","Manager   /   Allowlisted");
		flabbyStaffChatRolesConfigRole role=state.Role(selected);
		W("RoleHistory").SetEnabled(role && role.roleId>0);
		Label("RoleTitle","New role");
		Label("Creator","Creation date and creator unknown");
		Label("Members","");
		Label("Impact","No members");
		array<string> members={};
		int online;
		if (role)
		{
			Label("RoleTitle",role.m_sName);
			foreach (FCR_Record created : state.archive.events)
				if (created.subject=="role-"+role.roleId) Label("Creator","Created "+FCR_Review.Date(created.stamp)+" UTC   /   "+created.actor);
			foreach (flabbyStaffChatRolesConfigPlayer p : state.config.GetPlayers())
			{
				if (!p.m_aRoles.Contains(selected)) continue;
				members.Insert(state.Display(p.m_sBohemiaIdentifier));
				if (state.online.Contains(p.m_sBohemiaIdentifier)) online++;
			}
			Label("Impact",string.Format("Members   %1     /     Online   %2     /     Review impact before applying",members.Count(),online));
		}
		memberPage=Math.Clamp(memberPage,0,Math.Max(0,(members.Count()-1)/3));
		array<string> subset={};
		for (int i=memberPage*3;i<Math.Min(members.Count(),memberPage*3+3);i++) subset.Insert(members[i]);
		Label("Members",string.Join("   /   ",subset,true));
		W("MemberPrev").SetVisible(members.Count()>3);
		W("MemberNext").SetVisible(members.Count()>3);
		DrawSheet();
	}
	string notice;
	Widget best;
	float score;
	void Hints(bool gamepad)
	{
		string text="Keyboard & mouse     /     Select row     /     Review before Apply";
		if (gamepad) text="LB RB / L1 R1   Tabs     D-pad   Move     A / Cross   Select     B / Circle   Back";
		Label("Hints",text);
	}

	void Edge(string n,float x,float y,float width,float height)
	{
		Widget edge=W("Focus"+n);
		FrameSlot.SetPos(edge,x,y);
		FrameSlot.SetSize(edge,width,height);
	}

	override bool OnFocus(Widget w, int x, int y)
	{
		if (!root || !w) return false;
		float left,top,px,py,width,height;
		W("FCRPanel").GetScreenPos(px,py);
		w.GetScreenPos(left,top);
		w.GetScreenSize(width,height);
		WorkspaceWidget ws=GetGame().GetWorkspace();
		left=ws.DPIUnscale(left-px);
		top=ws.DPIUnscale(top-py);
		width=ws.DPIUnscale(width);
		height=ws.DPIUnscale(height);
		Edge("North",left,top,width,2);
		Edge("South",left,top+height-2,width,2);
		Edge("West",left,top,2,height);
		Edge("East",left+width-2,top,2,height);
		return false;
	}

	override bool OnMouseEnter(Widget w,int x,int y)
	{
		Hints(false);
		return false;
	}

	// Recompute neighbours from rendered geometry, excluding hidden admin actions.
	void FindNext(Widget parent, Widget from, float x, float y, int dx, int dy)
	{
		Widget w=parent.GetChildren();
		while (w)
		{
			if (w.IsVisible() && w.IsEnabled())
			{
				if (w!=from && (ButtonWidget.Cast(w) || EditBoxWidget.Cast(w) || SliderWidget.Cast(w)))
				{
					float a,b,c,d;
					w.GetScreenPos(a,b);
					w.GetScreenSize(c,d);
					a+=c*0.5-x;
					b+=d*0.5-y;
					float advance=a*dx+b*dy;
					float cost=advance+Math.AbsFloat(a*dy-b*dx)*2;
					if (advance>4 && cost<score)
					{
						best=w;
						score=cost;
					}
				}
				else if (w.GetChildren()) FindNext(w,from,x,y,dx,dy);
			}
			w=w.GetSibling();
		}
	}

	override bool OnController(Widget w, ControlID control, int value)
	{
		if (value<=0 || !state) return false;
		Hints(true);
		if (control==ControlID.BACK)
		{
			if (!confirm.IsEmpty()) return OnClick(W("Dismiss"),0,0,0);
			if (!sheet.IsEmpty()) CloseSheet();
			else return OnClick(W("Cancel"),0,0,0);
			return true;
		}
		if (control==ControlID.TABLEFT || control==ControlID.TABRIGHT)
		{
			if (!confirm.IsEmpty()) return true;
			int delta=1;
			if (control==ControlID.TABLEFT) delta=-1;
			if (!sheet.IsEmpty())
			{
				if (delta>0 && W("Later").IsEnabled()) SheetClick("Later");
				if (delta<0 && W("Earlier").IsEnabled()) SheetClick("Earlier");
				return true;
			}
			int dest=(tab+delta+5)%5;
			if (dest==3 && !state.admin) dest+=delta;
			SwitchTab(dest);
			return true;
		}
		if (control==ControlID.MENU && confirm.IsEmpty() && sheet.IsEmpty())
		{
			OpenSheet("review");
			return true;
		}
		int dx,dy;
		if (control==ControlID.LEFT) dx=-1;
		if (control==ControlID.RIGHT) dx=1;
		if (control==ControlID.UP) dy=-1;
		if (control==ControlID.DOWN) dy=1;
		if (!dx && !dy) return false;
		Widget from=GetGame().GetWorkspace().GetFocusedWidget();
		if (!from) from=w;
		if (dx && SliderWidget.Cast(from)) return false;
		if (from.GetName().StartsWith("Row") && ((dy<0 && from==W("Row0") && scroll>0) || (dy>0 && from==W("Row"+(rows-1)) && scroll+rows<keys.Count())))
		{
			scroll+=dy;
			Render();
			return true;
		}
		float x,y,width,height;
		from.GetScreenPos(x,y);
		from.GetScreenSize(width,height);
		best=null;
		score=100000;
		FindNext(root,from,x+width/2,y+height/2,dx,dy);
		if (best) GetGame().GetWorkspace().SetFocusedWidget(best);
		return true;
	}

	static void Receive(string action, string error, string data)
	{
		if (action=="history")
		{
			FCR_State reply=FCR_State.FCR_Parse(data);
			if (current && current.sheet=="history" && reply && reply.names.Count() && reply.names[0]==current.subject && reply.revision==current.sheetPage)
			{
				current.historyPage=reply;
				current.DrawSheet();
			}
			return;
		}
		if (action == "denied")
		{
			if (FCR_Launcher.entry) FCR_Launcher.entry.SetVisible(false);
			if (current) current.Close();
			return;
		}
		if (action == "error")
		{
			if (current)
			{
				current.busy = false;
				current.logbook.stale=error.Contains("changed");
				current.Note(error);
				current.Render();
			}
			return;
		}
		if (current && action == "open")
		{
			current.Note("Already open. Draft preserved.");
			return;
		}
		if (!current && action != "open") return;
		FCR_State next = FCR_State.FCR_Parse(data);
		if (!next || !FCR_Roles.Valid(next)) return;
		if (!current)
		{
			MenuBase opened = GetGame().GetMenuManager().OpenDialog(ChimeraMenuPreset.FCR_Management);
			if (!opened) return;
			current = new FCR_Menu();
			current.dialog = opened;
			current.root = opened.GetRootWidget();
			if (!current.root)
			{
				current = null;
				return;
			}
			// Layout swatches store the original 8-bit palette as normalised values.
			// Convert once for rendering, keeping the exact channel values for selection.
			for (int i = 0; i < 36; i++)
			{
				Widget swatch = current.W("Pick"+i);
				Color source = swatch.GetColor();
				current.palette.Insert(source.PackToInt());
				source.SRGBToLinear();
				swatch.SetColor(source);
			}
			current.root.AddHandler(current);
			current.root.SetZOrder(9999);
			GetGame().GetWorkspace().SetFocusedWidget(current.W("Search"));
		}
		current.state = next;
		current.sheet="";
		current.confirm="";
		current.logbook=new FCR_Review();
		current.logbook.original=data;
		current.Hints(false);
		current.SizeRows();
		EditBoxWidget.Cast(current.W("Search")).SetPlaceholderText("Search name or ID");
		current.pending.Clear();
		current.busy = false;
		current.selected = "";
		current.roleIndex = 0;
		current.review = 0;
		current.Set("UID", "");
		current.Set("Manager", "");
		current.LoadRole("");
		if (!next.admin && current.tab == 3) current.tab = 0;
		current.SwitchTab(current.tab);
		current.Note("Configuration loaded. Review staged edits before applying.");
	}

	Widget W(string n) { return root.FindAnyWidget(n); }
	void Label(string n, string v) { TextWidget.Cast(W(n)).SetText(v); }
	string Read(string n) { return EditBoxWidget.Cast(W(n)).GetText().Trim(); }
	void Set(string n, string v) { EditBoxWidget.Cast(W(n)).SetText(v); }
	void Note(string msg) { notice=msg; Label("Notice", msg); Label("DrawerHint",msg); }

	void Close()
	{
		root.RemoveHandler(this);
		dialog.Close();
		current = null;
	}

	void SizeRows()
	{
		float width,height;
		root.Update();
		root.GetScreenSize(width,height);
		rows=10;
		if (height>=950) rows=13;
		if (height>=1300) rows=16;
		if (height>=1900) rows=18;
		int stride=455/rows;
		for (int i=0;i<18;i++)
		{
			Widget row=W("Row"+i);
			row.SetVisible(false);
			FrameSlot.SetPosY(row,91+i*stride);
			FrameSlot.SetSizeY(row,stride-1);
			FrameSlot.SetSizeY(W("Cells"+i),stride-1);
			Widget child=W("Cells"+i).GetChildren();
			while (child)
			{
				FrameSlot.SetSizeY(child,stride-1);
				child=child.GetSibling();
			}
		}
	}

	void SwitchTab(int index)
	{
		if (state && W("Tab0"))
		{
			remembered[tab]=FocusedName();
			savedPage[tab]=scroll;
		}
		tab = index;
		filterIndex=0;
		scroll=savedPage[tab];
		array<string> views = {"Players","Roles","Settings","Managers","Advanced"};
		for (int i = 0; i < views.Count(); i++)
		{
			W(views[i]).SetVisible(i == tab);
			Color shade = Color.FromRGBA(17,25,29,255);
			if (i == tab) shade = Color.FromRGBA(78,52,20,255);
			W("Tab" + i).SetColor(shade);
		}
		W("Tab3").SetVisible(state.admin);
		W("ClearRoles").SetVisible(state.admin);
		W("ClearPlayers").SetVisible(state.admin);
		updating=true;
		Set("Search", "");
		updating=false;
		Render();
		if (remembered[tab].IsEmpty()) Focus("Tab"+tab);
		else Focus(remembered[tab]);
	}

	void AddRow(string key, string label)
	{
		string filter = Read("Search");
		filter.ToLower();
		string line = label + " " + key;
		line.ToLower();
		if (!filter.IsEmpty() && !line.Contains(filter)) return;
		if (keys.Contains(key)) return;
		if (tab!=1)
		{
			if (filterIndex==1 && !state.online.Contains(key)) return;
			if (filterIndex==2 && state.online.Contains(key)) return;
			bool active=state.Player(key) && !state.Player(key).m_aRoles.IsEmpty();
			if (filterIndex==3 && !active) return;
			if (filterIndex==4 && (active || !state.archive.FindProfile(key))) return;
		}
		keys.Insert(key);
		labels.Insert(label);
	}

	void Render()
	{
		keys.Clear();
		labels.Clear();
		if (tab == 0 || tab == 3)
		{
			if (tab == 3)
				foreach (string id : state.managers) AddRow(id,state.Display(id));
			for (int i = 0; i < state.online.Count(); i++)
				AddRow(state.online[i], state.names[i]);
			if (tab == 0)
			{
				foreach (FCR_Visit visit : state.archive.profiles) AddRow(visit.uid,state.Display(visit.uid));
				foreach (flabbyStaffChatRolesConfigPlayer p : state.config.GetPlayers())
				{
					if (state.online.Contains(p.m_sBohemiaIdentifier)) continue;
					string display = p.m_sName;
					if (display.IsEmpty()) display = p.m_sBohemiaIdentifier;
					AddRow(p.m_sBohemiaIdentifier,display);
				}
			}
		}
		else
		{
			foreach (flabbyStaffChatRolesConfigRole role : state.config.GetRoles())
				AddRow(role.m_sName, role.m_sName);
		}
		scroll=Math.Clamp(scroll,0,Math.Max(0,keys.Count()-rows));
		page=scroll/rows;
		Label("ListTitle","PLAYER");
		Label("StatusHeader","STATUS");
		Label("DetailHeader","PRIMARY");
		Label("TotalHeader","ROLES");
		if (tab==1)
		{
			Label("ListTitle","ROLE");
			Label("StatusHeader","PRIORITY");
			Label("DetailHeader","MEMBERS");
			Label("TotalHeader","ONLINE");
		}
		if (tab==3)
		{
			Label("DetailHeader","ACCESS");
			Label("TotalHeader","");
		}
		array<string> filters={"All","Online","Offline","Active","Former"};
		Label("FilterText",filters[filterIndex]);
		W("Filter").SetVisible(tab!=1);
		for (int j=0;j<rows;j++)
		{
			int idx=scroll+j;
			string row="Row"+j;
			W(row).SetVisible(idx<keys.Count());
			if (idx>=keys.Count()) continue;
			string key=keys[idx];
			string status="Offline";
			if (state.online.Contains(key)) status="Online";
			string detail="None";
			string total="";
			string picked=Read("UID");
			Color tint=Color.White;
			if (tab==1)
			{
				picked=selected;
				flabbyStaffChatRolesConfigRole r=state.Role(key);
				status=r.m_iPriority.ToString();
				detail=state.Impact(key).ToString();
				tint=FCR_Color.Read(r.m_sColor);
				int num=0;
				foreach (string uid : state.online)
					if (state.Player(uid) && state.Player(uid).m_aRoles.Contains(key)) num++;
				total=num.ToString();
			}
			else if (tab==3)
			{
				picked=Read("Manager");
				if (state.managers.Contains(key)) detail="Manager";
			}
			else
			{
				flabbyStaffChatRolesConfigPlayer entry=state.Player(key);
				if (entry && !entry.m_aRoles.IsEmpty())
				{
					detail=state.Ordered(entry)[0];
					tint=FCR_Color.Read(state.Role(detail).m_sColor);
					total=entry.m_aRoles.Count().ToString();
				}
				else if (state.archive.FindProfile(key)) detail="Former";
			}
			W(row).SetColor(Shade(key==picked));
			Label(row+"Text",labels[idx]);
			Label("Status"+j,status);
			Label("Detail"+j,detail);
			Label("Total"+j,total);
			W("Detail"+j).SetColor(Color.White);
			W(row+"Text").SetColor(Color.White);
			if (tab==1) W(row+"Text").SetColor(Legible(tint));
			if (tab==0) W("Detail"+j).SetColor(Legible(tint));
		}
		Label("Page", string.Format("%1 - %2   /   %3",Math.Min(keys.Count(),scroll+1),Math.Min(keys.Count(),scroll+rows),keys.Count()));
		Label("Revision",string.Format("Revision %1     /     %2 staged edits",state.revision,pending.Count()));
		Label("NamesText","Update names on connection     " + Flag(state.config.m_bUpdatePlayerNamesOnConnections));
		Label("StrictText","Require matching name and ID     " + Flag(state.config.m_bRequireNameAndGuidMatch));
		review = Math.Clamp(review,0,Math.Max(0,pending.Count()-1));
		PlayerView();
		DrawData();
	}

	string Flag(bool enabled)
	{
		if (enabled) return "ON";
		return "OFF";
	}

	string Choice()
	{
		int count = state.config.GetRoles().Count();
		if (!count) return "";
		roleIndex = (roleIndex + count) % count;
		return state.config.GetRoles()[roleIndex].m_sName;
	}

	void PlayerView()
	{
		string id = Read("UID");
		int idx = state.online.Find(id);
		string display = "Select a player";
		if (!id.IsEmpty()) display=state.Display(id);
		flabbyStaffChatRolesConfigPlayer p = state.Player(id);
		if (p && !p.m_sName.IsEmpty()) display = p.m_sName;
		if (idx >= 0) display = state.names[idx];
		Label("PlayerName",display);
		Label("Choice",Choice());
		Label("Assignments","No roles assigned");
		Label("PlayerPreview","");
		if (!p || p.m_aRoles.IsEmpty()) return;
		array<string> ordered = state.Ordered(p);
		string prefix = string.Join(" | ",ordered,true);
		Label("Assignments",prefix);
		Label("PlayerPreview","[ " + prefix + " ] | " + display + ": Hello!");
		W("PlayerPreview").SetColor(FCR_Color.Read(state.Role(ordered[0]).m_sColor));
	}

	void LoadRole(string name)
	{
		selected = name;
		updating = true;
		Set("RoleName",name);
		Set("Rank","0");
		string rgba = "176 193 201 255";
		flabbyStaffChatRolesConfigRole r = state.Role(name);
		if (r)
		{
			Set("Rank",r.m_iPriority.ToString());
			rgba = "255 255 255 255";
			if (!r.m_sColor.IsEmpty()) rgba = r.m_sColor;
		}
		array<string> parts = {};
		rgba.Split(" ",parts,true);
		for (int i = 0; i < 4; i++)
		{
			SliderWidget slider = SliderWidget.Cast(W("Slide"+i));
			slider.SetRange(0,255);
			slider.SetStep(1);
			Set("Value"+i,parts[i]);
		}
		updating = false;
		UpdateColor("");
	}

	bool ValidHex()
	{
		string value = Read("Hex");
		if (value.StartsWith("#")) value = value.Substring(1,value.Length()-1);
		value.ToUpper();
		string alphabet = "0123456789ABCDEF";
		for (int i = 0; i < value.Length(); i++)
			if (alphabet.IndexOf(value.Substring(i,1)) < 0) return false;
		return value.Length() == 6 || value.Length() == 8;
	}

	string RGBA()
	{
		return Read("Value0")+" "+Read("Value1")+" "+Read("Value2")+" "+Read("Value3");
	}

	void UpdateColor(string source)
	{
		updating = true;
		string digits = "0123456789ABCDEF";
		if (source == "Hex")
		{
			string code = Read("Hex");
			code.Replace("#","");
			code.ToUpper();
			if (code.Length() != 6 && code.Length() != 8)
			{
				updating = false;
				return;
			}
			for (int z = 0; z < code.Length(); z++)
			{
				if (digits.IndexOf(code.Substring(z,1)) < 0)
				{
					updating = false;
					return;
				}
			}
			for (int h = 0; h < code.Length(); h += 2)
			{
				int hi = digits.IndexOf(code.Substring(h,1));
				int lo = digits.IndexOf(code.Substring(h+1,1));
				if (hi < 0 || lo < 0)
				{
					updating = false;
					return;
				}
				int channel = 16*hi+lo;
				Set("Value"+(h/2),channel.ToString());
			}
		}
		string hex = "#";
		for (int i = 0; i < 4; i++)
		{
			SliderWidget slider = SliderWidget.Cast(W("Slide"+i));
			if (source == "Slide"+i) Set("Value"+i,Math.Round(slider.GetCurrent()).ToString());
			int v = Math.Clamp(Read("Value"+i).ToInt(),0,255);
			slider.SetCurrent(v);
			hex += digits.Substring(v/16,1)+digits.Substring(v%16,1);
		}
		if (source != "Hex") Set("Hex",hex);
		Color color = FCR_Color.Read(RGBA());
		W("Swatch").SetColor(color);
		W("Preview").SetColor(color);
		string example = Read("RoleName");
		if (example.IsEmpty()) example = "ROLE";
		Label("Preview","[ " + example + " ] | Player: Hello everyone!");
		updating = false;
	}

	override bool OnChange(Widget w, bool finished)
	{
		if (updating || !state) return false;
		if (w == W("Search"))
		{
			scroll = 0;
			Render();
		}
		else if (w == W("UID") || w==W("Manager")) Render();
		else if (tab == 1) UpdateColor(w.GetName());
		return false;
	}

	void Stage(FCR_Edit edit)
	{
		if (pending.Count() >= 128)
		{
			Note("Apply this batch before adding more edits.");
			return;
		}
		FCR_State test=FCR_State.FCR_Parse(state.FCR_Pack());
		string error = edit.Execute(test,state.admin);
		if (!error.IsEmpty())
		{
			Note(error);
			return;
		}
		pending.Insert(edit);
		state=logbook.Replay(pending,-1,true);
		review = pending.Count()-1;
		if (edit.action == "role") LoadRole(edit.value);
		if (edit.action == "delete" || edit.action == "clearRoles") LoadRole("");
		if (edit.action == "role") Note("Role saved to draft. Select Apply to update the server.");
		else Note("Change added to draft. Select Apply to save.");
		Render();
	}

	void Ask(string action, string message)
	{
		if (!action.IsEmpty()) returnName=FocusedName();
		confirm = action;
		depIndex=0;
		Label("Warning",message);
		Render();
		if (action.IsEmpty()) Focus(returnName);
		else Focus("Dismiss");
	}

	void Request(string action)
	{
		SCR_PlayerController pc = SCR_PlayerController.Cast(GetGame().GetPlayerController());
		if (!pc) return;
		string data;
		if (action == "apply")
		{
			if (pending.IsEmpty())
			{
				Note("Use Save role changes first, then Apply.");
				return;
			}
			JsonSaveContext w = new JsonSaveContext();
			w.WriteValue("edits",pending);
			data = w.SaveToString();
			if (data.Length() > 24000)
			{
				Note("Draft too large. Cancel and use smaller batches.");
				return;
			}
		}
		sentAt = System.GetTickCount();
		busy = true;
		Note("Waiting for server...");
		pc.FCR_Request(action,state.revision,data);
	}

	override bool OnClick(Widget w, int x, int y, int button)
	{
		if (busy && System.GetTickCount() - sentAt < 10000) return true;
		if (busy)
		{
			busy = false;
			Note("Request timed out. Refresh to check the server before retrying.");
			return true;
		}
		string n = w.GetName();
		if (!confirm.IsEmpty())
		{
			if (n=="DepPrev" || n=="DepNext")
			{
				if (n=="DepPrev") depIndex--;
				else depIndex++;
				DrawSheet();
				return true;
			}
			if (n != "Confirm" && n != "Dismiss") return true;
			string target = confirm;
			Ask("","");
			if (n == "Dismiss") return true;
			if (target=="undo") RemoveEdits();
			else if (target=="discard")
			{
				pending.Clear();
				Rebuild();
				CloseSheet();
			}
			else if (target=="forget") Stage(FCR_Edit.Make("forget",Read("UID")));
			else if (target == "delete") Stage(FCR_Edit.Make("delete",selected));
			else if (target == "clearRoles" || target == "clearPlayers") Stage(FCR_Edit.Make(target));
			else if (target == "cancel") Close();
			else Request(target);
			return true;
		}
		if (!sheet.IsEmpty()) return SheetClick(n);
		if (n.StartsWith("Tab"))
		{
			SwitchTab(n.Substring(3,1).ToInt());
			return true;
		}
		if (n.StartsWith("Row"))
		{
			int row = scroll+n.Substring(3,n.Length()-3).ToInt();
			if (row >= keys.Count()) return true;
			if (tab == 0) Set("UID",keys[row]);
			else if (tab == 3) Set("Manager",keys[row]);
			else
			{
				string key = keys[row];
				LoadRole(key);
				if (tab != 1) SwitchTab(1);
			}
			Render();
			return true;
		}
		if (n.StartsWith("Pick"))
		{
			Color picked = Color.FromInt(palette[n.Substring(4,n.Length()-4).ToInt()]);
			Set("Value0",Math.Round(picked.R()*255).ToString());
			Set("Value1",Math.Round(picked.G()*255).ToString());
			Set("Value2",Math.Round(picked.B()*255).ToString());
			UpdateColor("");
			return true;
		}
		switch (n)
		{
			case "Drawer": OpenSheet("review"); return true;
			case "ProfileHistory": OpenSheet("history",Read("UID")); return true;
			case "RoleHistory": if (state.Role(selected)) OpenSheet("history","role-"+state.Role(selected).roleId); return true;
			case "Forget": Ask("forget","Delete this former profile and all its personal history on Apply?"); return true;
			case "MemberPrev": memberPage--; break;
			case "MemberNext": memberPage++; break;
			case "Filter": filterIndex=(filterIndex+1)%5; scroll=0; break;
			case "Prev": scroll-=rows; break;
			case "Next": scroll+=rows; break;
			case "NextRole": roleIndex++; break;
			case "BackRole": roleIndex--; break;
			case "Assign": Stage(FCR_Edit.Make("assign",Read("UID"),Choice())); break;
			case "Unassign": Stage(FCR_Edit.Make("unassign",Read("UID"),Choice())); break;
			case "New": LoadRole(""); break;
			case "Stage":
				if (!ValidHex())
				{
					Note("Use six or eight hexadecimal digits.");
					return true;
				}
				Stage(FCR_Edit.Make("role",selected,Read("RoleName"),RGBA(),Read("Rank"))); break;
			case "Delete":
				if (selected.IsEmpty()) Note("Select a saved role first.");
				else Ask("delete",string.Format("Delete %1 from %2 players? Other roles will remain.",selected,state.Impact(selected)));
				break;
			case "Names": Stage(FCR_Edit.Make("names")); break;
			case "Strict": Stage(FCR_Edit.Make("strict")); break;
			case "Allow": Stage(FCR_Edit.Make("allow",Read("Manager"))); break;
			case "Deny": Stage(FCR_Edit.Make("deny",Read("Manager"))); break;
			case "Refresh": Ask("refresh","Discard the draft and fetch current server settings?"); break;
			case "Reload": Ask("reload","Discard the draft and load the role file for all players?"); break;
			case "ClearPlayers": Ask("clearPlayers",string.Format("Clear assignments from %1 records? History remains.",state.config.GetPlayers().Count())); break;
			case "ClearRoles": Ask("clearRoles",string.Format("Clear %1 roles and %2 assignment records? Profiles remain.",state.config.GetRoles().Count(),state.config.GetPlayers().Count())); break;
			case "Apply": Request("apply"); return true;
			case "Cancel":
				if (pending.IsEmpty()) Close();
				else Ask("cancel","Discard all staged edits?");
				return true;
			default: return false;
		}
		Render();
		return true;
	}
}

class FCR_Launcher : ScriptedWidgetEventHandler
{
	static Widget entry;

	override bool OnClick(Widget w, int x, int y, int button)
	{
		SCR_PlayerController pc = SCR_PlayerController.Cast(GetGame().GetPlayerController());
		if (pc) pc.FCR_Request("open");
		return true;
	}
}

modded class EditorAttributesDialogUI
{
	protected Widget m_FCR_Button;
	protected ref FCR_Launcher m_FCR_Launcher;

	override void OnMenuOpen()
	{
		super.OnMenuOpen();
		if (!flabby_StaffChatRolesGameModeComponent.Get()) return;
		// AttributeMenu is the scenario card. The dialog root spans the entire screen.
		Widget card = GetRootWidget().FindAnyWidget("AttributeMenu");
		if (!card) return;
		m_FCR_Button = GetGame().GetWorkspace().CreateWidgets("{6B782E385D91CBA1}UI/layouts/StaffChatRoles/Setup.layout", card);
		if (!m_FCR_Button) return;
		m_FCR_Launcher = new FCR_Launcher();
		m_FCR_Button.AddHandler(m_FCR_Launcher);
		m_FCR_Button.SetVisible(false);
		FCR_Launcher.entry = m_FCR_Button;
		SCR_PlayerController pc = SCR_PlayerController.Cast(GetGame().GetPlayerController());
		if (pc) pc.FCR_Request("access");
	}

	override void OnMenuClose()
	{
		if (FCR_Launcher.entry == m_FCR_Button) FCR_Launcher.entry = null;
		if (m_FCR_Button) m_FCR_Button.RemoveFromHierarchy();
		m_FCR_Launcher = null;
		super.OnMenuClose();
	}
}
