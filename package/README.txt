Frontiers Ghost Co-op
=====================

See your friends as ghost Sonics running around the same island, live over the internet.
Each player plays their own game and their own save. Ghosts have no collision and do not
affect gameplay.

Install
-------
1. Install HedgeModManager and point it at Sonic Frontiers.
2. Install this mod (Install mod > pick this zip) and tick it.
3. Launch the game with "Play" in Steam.
Everyone needs the same version of this mod.

If the game says "Steam is in offline mode": delete the file steam_appid.txt in the
game folder and create an empty FOLDER with that exact name instead.

Playing together (Steam mode, the default)
------------------------------------------
- Be friends on Steam. That's it: no IPs, no ports, no VPN.
- The mod finds Steam friends who are playing Sonic Frontiers and connects through
  Steam's servers automatically. Names come from your Steam profiles.
- Ghosts appear when you are on the same island / Cyber Space stage.

Host / Client modes (optional)
------------------------------
Direct connection by IP, for players who aren't Steam friends. The host needs UDP port
27420 reachable (router port forward or a VPN like Tailscale); clients enter the host's
IP as four numbers in Configure.

Solo test
---------
Turn on "Echo test", load into an island and run around: a second Sonic should follow
you 1 second behind, 2 m to the side.

Problems? Send FrontiersGhost.log (next to the DLL).

Note: HedgeModManager 8 beta crashes when typing in text boxes, which is why the
settings only use numbers and dropdowns.
