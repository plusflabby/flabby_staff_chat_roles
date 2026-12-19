**Arma Reforger - Staff Chat Roles** adds prefixes to player messages for easy staff ID. Roles are stored and auto-applied, enhancing communication and clarity.

# Arma Reforger Mod Workshop
[reforger.armaplatform.com/workshop/62E065F712211563](https://reforger.armaplatform.com/workshop/62E065F712211563)

# Description
**Arma Reforger - Staff Chat Roles** is a project designed to enhance server communication by adding role-based prefixes to player chat messages. Assigned roles, such as abbreviations ("ADM") or full titles ("Moderator"), are displayed alongside player names in chat, making staff easily identifiable. These roles are stored in a persistent configuration file, ensuring data is retained across server restarts and allowing admins to manage roles efficiently. The system seamlessly integrates with chat, automatically applying prefixes when players send messages, improving organization, transparency, and server management.

Support: https://flabby.dev/discord

# Commands
## Add role to player
`#cr player add [Role-Name] [Bohemia-Identifier]`
## Remove role from player
`#cr player remove [Role-Name] [Bohemia-Identifier]`
## Remove roles from all players
`#cr player clearall`
## Add new role
`#cr role add [Role-Name]`
## Remove role
`#cr role remove [Role-Name]`
## Remove all roles in config and on players
`#cr role clearall`
## Edit role to a new name
`#cr role edit name [Role-Name] [New-Role-Name]`
## Edit role message color
`#cr role edit color [Role-Name] [R] [G] [B] [A]`

# Examples
- #cr role add MOD
- #cr role edit name MOD ADMIN
- #cr role edit color ADMIN 255 0 255 255
- #cr player add ADMIN c68a383e-209a-4e78-b61e-ff36cf338235

## Management

Type `#cr` without arguments or choose **Staff Chat Roles** in Game Master setup. Logged-in server administrators can add trusted Bohemia IDs on the Allowlist tab. The same list grants management commands outside Game Master. Game Master status alone grants no access. RCON remains administrator-only.

- **Players** searches connected players and saved assignments. Select a player or enter a Bohemia ID. Use the arrows to choose a role, then assign or remove it.
- **Roles & colours** creates and edits roles. Pick a swatch or adjust RGBA (0–255). Six hex digits keep the current opacity. Eight set it. Select **Save role changes** to update the draft, then **Apply** to save it on the server. RGB and hex use sRGB, and opacity stays linear. Higher priorities appear first and set the whole line colour. For example, ADMIN at 80 precedes SUPPORT at 40 regardless of assignment order. Ties preserve assignment order, including after a rename.
- **Settings** controls automatic name updates and strict name matching. An empty name is captured when its ID connects even when later automatic updates are disabled.
- **Advanced** explains file editing, refreshes from the active server or reloads the role file from disk. Only logged-in administrators can clear all assignments, clear all roles or change the allowlist. Clearing roles removes active assignments. Former profiles and their history remain.

**Apply** saves staged edits together. **Cancel** drops them. An outdated draft stays available for review. Note the intended changes, refresh, then reapply them. Direct commands take effect immediately and can invalidate a draft. `#cr update` reloads role data from disk.

## Upgrade and recovery

Back up the server profile before upgrading. Keep the existing `$profile:CustomColoredRoles_Config.json` and its `pConfig` wrapper. Roles without `m_iPriority` default to zero. The server stores manager IDs in `$profile:StaffChatRoles_Managers.json`. Use the panel to change them. Offline edits to the manager file require a restart.

The server reads compact and indented JSON and writes indented JSON on save. To edit by hand, finish pending edits, back up the role file, keep the existing keys and IDs, then save as UTF-8 and use **Reload role file** or `#cr update`. The server validates the file before activating it.

The server adds stable numeric role IDs on the first successful save. Leave those IDs intact during file edits. A new role can omit its ID. Before migrating a pre-existing role file the server copies it to `CustomColoredRoles_Config.json.original`. Keep a separate backup of the entire profile.

The server stores profiles and history in `$profile:CustomColoredRoles_Config.json.history.json`. All authorised managers can see connection dates, role changes and attribution. The directory includes online players and current and former role holders. Visitors who never receive a role do not get a permanent profile. Offline grants show unknown connection dates until observed. First recorded means the first observed connection as a role holder since tracking began. Dates use server UTC. RCON records show RCON, and reload records distinguish the reload operator from the external author.

Use **History** on Players or Roles to fetch older changes six at a time. A logged-in admin can delete a former profile by selecting it, confirming **Delete former profile**, then applying. This removes that subject's personal history. It does not erase backup copies or attribution on other records.

An interrupted save leaves `$profile:StaffChatRoles_Pending.json` for startup recovery. If recovery fails, stop the server, preserve the three data files and pending journal for diagnosis, restore a consistent backup of the role, manager and history files and move the failed pending file out of the profile before restarting. Avoid editing the files while a save is underway.

## Arma Public License Share Alike (APL-SA) [(LINK)](https://www.bohemia.net/community/licenses/arma-public-license-share-alike)