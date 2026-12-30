# Fusion Client

**Fusion Client 2.3** - a feature-packed DDNet client built on TClient 10.9.0 and DDNet 20.3.

[Discord](https://discord.gg/V2shbmtqG7) - [GitHub](https://github.com/FusionSoloTeam/FusionClient)

### Credits

- Fusion Client by **artixion / FusionSoloTeam**.
- Based on TClient, originally made by **Tater (sjrc6)**, with SollyBunny, PeBox, Teero and ChillerDragon among other TClient contributors. Thanks to tela for the logo design and Solly for the SVG.
- Includes BestClient-derived code from the BestProject Team, inherited through TClient.
- Base game upstream is DDNet, originally from DDRace and Teeworlds by Magnus Auvinen.

Fusion features live in **Settings - Fusion** and **Settings - TClient**, plus the standalone **Profiles** and **Configs** pages. Both settings pages share one searchable module list (`Modules: N - search matches: N`). Most standalone Fusion `fc_*` features are off by default in 2.3, so switch on the ones you want. Old `tc_*` config names still load and are migrated to `fc_*` where applicable.

### Performance and graphics

- **Vulkan frame generation** (`gfx_frame_generation`) - interpolated intermediate frames at 2x, 3x or 4x, or off. Vulkan only, in Settings - Graphics.
- **VRAM / RAM budgets** - allocations above `fc_vram_limit` or `fc_ram_limit` spill to system RAM, optional fallback when VRAM is full (`fc_vram_fallback`), and oversized textures can be downscaled (`fc_texture_max_size`). A HUD overlay shows VRAM/RAM use and loaded map textures (`fc_info_vram`, `fc_info_textures`). Reapply with `tc_reload_textures`.
- **Animated and video assets** - drop `.gif`, `.mp4`, `.webm`, `.mkv`, `.mov` or `.avi` files into `assets/` or `skins/` and pick them in Settings - Assets (badged `[ANIM]`). Can animate game, HUD, particles, emoticons, extras and entities, with alpha keying, FPS cap, speed and frame limits.
- **Modern UI** (`fc_modern_ui`) - classic, dark or white interface, panel translucency, animated startup card, page transitions, glass panels and hover easing.
- **Discord Rich Presence** as Fusion Client (`fc_discord_rpc`), plus process priority controls - high priority for the client, normal priority for Discord (`fc_high_process_priority`, `fc_discord_normal_process_priority`).

### Input, prediction and anti-latency

- **Input-ahead modes** (`tc_inputs`) - None, Tater/Fast, Best, Saiko, Delta, F, Cloud, Fusion and Ascend. Each mode has its own amount, smoothing, latency compensation and interpolation options, plus apply-to-others toggles (`tc_fast_input*`, `tc_best_input_*`, `tc_saiko_input_*`, `tc_delta_input_*`, `tc_f_input_*`, `tc_cloud_input_others`, `fc_fusion_amount`, `fc_fusion_smoothing`, `fc_ascend_input_*`).
- **Anti-latency suite** - remove prediction and anti-ping while frozen (`tc_remove_anti` with tick counts and delay), do not predict others while frozen, adjustable prediction margin while frozen, predict teleport, solo and laser tiles and your own guns, prediction margin that auto-adjusts on lag spikes, and `cl_showpred` peak, color and extreme-difference coloring.
- **Improved anti-ping** - negative buffer, stable-direction optimism, uncertainty scale, interaction-radius-only mode, and smooth prediction margin.
- **Lag smoothing** (`fc_lag_smooth*`) - glide smoothly after packet-loss stalls instead of snapping, with stall threshold, ease time, minimum jump and extrapolate-while-frozen options.
- **Kill hold** (`fc_kill_hold`, `fc_kill_hold_ms`) - holding a `kill` bind only kills after the hold time; releasing early cancels it.
- **Kill effects** (`fc_kill_effect*`) - when a tee dies by the kill bind or a death tile, a visual effect plays at the death: green portal (plus an exit portal at your spawn), jet strike (jet flies in, boom), falling anvil, or random each death. Optional other players / weapon kills, size, shake and color.
- **Mouse and aim misc** - limit mouse to screen, scale max mouse distance, hammer rotates with cursor, cursor scale, and allow any resolution (`tc_allow_any_res`).

### Camera

- **Dynamic camera** (`fc_dynamic_camera*`) - zoom in and out with speed, with curve, strength, speed range, smoothing, zoom-out limit, and separate toggles for others, frozen and hooking states.
- **Drift camera** (`fc_drift_camera*`) - camera leads or lags your movement vector, with axis choice, max offset, speed reference and smoothing.
- **Camera tilt** (`fc_camera_tilt*`) - view rolls with velocity, with axis modes, max angle, curve, fit-zoom so the screen stays covered, and the same state toggles.
- **Camera deadzone** (`fc_camera_deadzone`, `fc_camera_deadzone_speed`) - camera holds still while your tee stays near screen center.
- **Cinematic spectate camera** (`fc_cinematic_cam*`) plus smooth camera flights on respawn, teleport and spectate (`fc_smooth_respawn_camera`, `fc_smooth_camera_teleport`, `fc_smooth_camera_spec`).
- **Custom aspect ratio** (`fc_custom_aspect_ratio*`) - preset or custom fraction, applied to game only, full screen, game without HUD, or stretched.
- **Center lines** (`tc_show_center*`, width and color) and a cursor in free spectate (`tc_render_cursor_spec*`).

### HUD and HUD editor

- **Draggable HUD editor** - press **HUDE** in the ESC menu to drag, resize and snap 19 modules with per-module popups for position, scale, enable state and background. Modules include Score, Movement Info, Game Timer, Health/Ammo, Player State, Spectator Count, Dummy Actions, Local Time, FPS/Ping, Frozen Text, Swap Timer, Frozen Tee HUD, Keystrokes, Vote, VRAM/RAM Info, Above/Below, Last Alive, Emote Wheel and Finish Prediction. Layouts persist automatically.
- **Keystrokes HUD** (`fc_keystrokes`) with LMB/RMB clicks-per-second (`fc_keystrokes_cps`).
- **Finish prediction** (`fc_finish_prediction*`) - predicted remaining and total race time from current or average measured speed, with smoothing and millisecond/percent display options.
- **Movement Info extras** - dummy position, speed and angle next to your own (`tc_showhud_dummy_*`), smaller one-line HUD, checkpoint display and vote percent.
- **Frozen-tee HUD** (`tc_frozen_tees_hud*`) and frozen/alive text (`tc_frozen_tees_text`) - skins or ninja icons, size, max rows, team-only mode.
- **Player indicator** (`tc_player_indicator*`) - radial off-screen markers as circles or tiny tees, with alive/frozen/being-saved colors, variable distance offset, hide-on-screen-tees, freeze-only and team-only modes, and war-list group coloring.
- **Above / below / same-position notify** (`fc_notify_when_*_pos_player`) with wall check and screen position.
- **Last alive notify** (`tc_last_notify*`), **mini-debug** (position and angle), **mini vote HUD** (`tc_mini_vote_hud`) and **swap timer** (`fc_enable_swap_timer`).
- **Status bar** (`tc_statusbar*`) - own settings tab, item scheme codes for angle, ping, prediction, coords, local time, race time, FPS, velocity and zoom, plus labels, 12-hour clock, seconds, colors, alpha and height.
- **Coordinates above nameplates** (`fc_coord`, `fc_coord_size`) and scoreboard extras - gradient team blocks, friends-first / war-last sorting, right-click player popup with per-player notes and per-player halo/wings overrides.

### Chat, social and automation

- **Chat quality of life** - scrolling, cursor in chat, click a tee or nick to insert the name, click a "spec me" line to spectate (`fc_chat_spec_click`), no empty input gap (`fc_better_chat_no_input_gap`), save unsent text, muted players diverted to console, wrong-keyboard-layout command hint, regex ignore filter (`tc_regex_chat_ignore`), hide enemy chat, and customizable server/client/war/friend/spectator prefixes.
- **Smooth chat** (`fc_smooth_chat_*`) - animated typing, send animation and caret animation.
- **Chat log** (`fc_chat_log`) - saves chat to `chatlog/` with 7-day pruning, browsable in the **Chat Logs** tab under Settings - Fusion.
- **Gradient chat and nameplates** (`fc_gradient_chat*`, `fc_nameplate_gradient*`) - nicknames and messages tinted from skin/appearance colors, animated gradient nicks, clans and all text.
- **GIF chat** (`fc_gif_chat`) - Tenor and Giphy links render as animations inline in chat.
- **UwU / Cute Chat** (`fc_uwu_chat*`) - rewrites your outgoing chat with stutters, doubled or shifted letters, pet words, emotes and soft signs, each with probability sliders and editable word/emote lists. Never rewrites team chat, whispers or mentions.
- **Hover notifications** (`fc_hover_message*`) - system messages as corner toasts in four placements, optional hover-only mode, history while chat is open, and max active/history counts.
- **Notifications** - moved while tabbed out or moved in spectate (with on-screen text), switch-button press (`@num` / `@type` template), listed player joining (`fc_auto_notify_*` with `@nick` substitution), and **react-to-bypass** (`fc_react_bypass`) which re-applies mute/war/heart when a listed player changes nick.
- **Automation** - auto-reply to muted players and while minimized, auto-vote-no on map change when far behind, run commands on connect and on join with tick delay (`tc_execute_on_connect`, `tc_execute_on_join`), anti-unspectate confirmation (`fc_anti_unspectate`), and finish automation - rename near finish, `/unlock` near finish, delayed finish chat message, and screenshot on finish.
- **Chat-invoked commands** - `!sendpos` broadcasts your position and receivers see fading markers (`fc_sendpos_markers`), `!hours` / `!findhours [name]` looks up DDNet playtime, `!startteam N` auto-invites friends. Built-in chat binds also ship `.findplayer`, `.findskin`, `.copyskin`, `.copycolor`, `.backupprofile`, tracker commands, `.findtele` / `.findfinish`, war/team list shortcuts and kaomoji (`!shrug`, `!flip`, `!unflip`, `!cute`, `!lenny`).
- **Chat binds system** - type a trigger like `!war` to run a console command (`bindchat`, `bindchats`, `unbindchat`, `unbindchatall`, `bindchatdefaults`), with an editor in the Chat Binds tab.
- **War list** (`tc_warlist*`) - own tab, colored enemy/team groups with name/clan entries and reasons shown in chat, scoreboard, spectate and nameplates, with indicator integration. Commands: `war_name`, `war_clan`, `remove_war_name`, `remove_war_clan` and their `_index` variants.
- **Friend list with hearts** - Fusion - Friendlist tab, friends with custom heart types (name, color, priority) shown in prefixes and scoreboard, plus a Prioritized Friends section in the server browser. Commands: `friend`, `unfriend`, `update_heart_type`, `add_heart_entry`.
- **Custom client detection** (`fc_custom_clients*`) - identify other players by skin-color-encoded ID and show client icons on the scoreboard and nameplates, optionally tinted to their tee. Recognizes Kaizo, Duck & Infclass, Gamer 0.7, ZillyWoods, F-Client, Rushie, Ascend, ChillerbotUX, BestClient, TaterClient and Fusion. Sharing your own ID is opt-in and off by default.
- **Skin profiles** - save and apply whole looks from the Profiles page or `add_profile`, with per-field toggles for skin, name, clan, flag, colors and emote (`tc_profile_*`).
- **Bind wheel** - radial command selector on a hold-bind (`+bindwheel`), managed with `add_bindwheel`, `remove_bindwheel` and `delete_all_bindwheel_binds`, with animated opening and an emote wheel layout option (circle / horizontal / vertical, `fc_emote_wheel_layout`).
- **Background draw** - draw and erase freehand strokes on the map background (`+bg_draw`, `+bg_draw_erase`), saved per map with autosave, and optionally usable as client-side time checkpoints.

### Tee, aura and effect visuals

- **Celestial aura** (`fc_celestial_*`) - halo, wings, particles and dummy toggles, halo and wing size, glow, animation, particle density and halo follow-trail. Wing styles: crimson feathered, dragon, void and angel (`fc_wings_type`), with velocity rotation and shoulder offset.
- **Black Frost** (`fc_black_frost_*`) - ice shards and frost motes orbiting your tee on erratic paths.
- **Idle aura** (`fc_player_idle_*`, `fc_idle_aura_type`) - Starfall or Clock aura after standing still, with particle count and radius.
- **Skin gradient** (`fc_skin_gradient*`) - animated glowing two-color gradient over the tee skin, diagonal/vertical/horizontal/radial, with bands, speed, intensity and glow.
- **Tee tentacles** (`fc_tentacles*`) - living tentacles grow from your tee, reach walls and targets, coil on a hooked player and writhe while idle, with count, length, thickness, speed and color options.
- **Interactive pet** (`fc_interactive_pet*`) - a jelly sprite that darts around your tee, bounces off tiles, reacts to hammer, players and walls, with speech bubbles, expressions and optional hitbox collision. Plus the classic follower pet (`tc_pet_*`).
- **Weapon idle flourishes** (`fc_weapon_idle_*`) - twirl, toss, figure-8, helicopter, loop and slash animations while standing still. Manual triggers: `tc_weaponanim`, `tc_weaponanim_twirl`, `tc_weaponanim_toss`, `tc_weaponanim_combo`.
- **Appearance toggles** - tiny tees, white-feet skin substitution, weapons-as-gun sprite, colored/darkened frozen skins, mute others' sounds, fake CTF flags, volleyball "better ball" skins, dummy-specific gameskin (`fc_dummy_gameskin`), rainbow tees/weapons/hook (`tc_rainbow_*`), and reverts for frozen katana, old team colors and hook line tip.
- **Motion and trails** - tee motion blur for self, dummy and others (`tc_motion_blur*`), cursor motion blur and cursor trail (`fc_cursor_trail*`), tee trails with five color modes (`tc_tee_trail*`).
- **Jelly tee** (`fc_jelly_tee*`), **idle breathing** (`fc_tee_breathing*`), **hitbox display** (`fc_show_hitbox*`, `tc_show_player_hit_boxes`), nameplate extras (ping circle, country flag, skin name) and flying kite nameplates (`fc_flying_name_plates*`).

### Hooks, weapons and the world

- **Custom hook styles** (`fc_hook_style`) - Whirlwind, Black hole, Magic, Fire, Troll, Rainbow, Lightning, Tentacle and Frost, each with colors and per-style parameters (wind eye/gust/dust/leaves/spin, black-hole disk and streaks, magic runes and sparkles, fire embers and smoke, rainbow glitter and rays, lightning arcs and branches, tentacle suckers and slime, frost crystals, mist and snow). Includes grown-while-holding charge, styled rope and grip rings, tether lasso with corner brackets, and gathered-energy motes with a burst on release.
- **Action effects** - air-jump light ring (`fc_air_jump*`), glowing hammer slash (`fc_hammer_slash*`).
- **Freeze lightning** (`fc_freeze_lightning*`) - lightning bolt, frost nova or ice shards when a tee freezes, with branches, color, impact flash, screen shake, and an in-menu preview.
- **Weapon glows** - laser, shotgun and rocket glow (`fc_laser_glow*`, `fc_shotgun_glow*`, `fc_rocket_glow*`) with color, power and Classic/Prism/Pulse/Crystal/Plasma/Aurora modes, plus a meme nuke rocket explosion (`tc_meme_nuke_*`).
- **Dynamic crosshair** (`fc_crosshair*`) - ring, cross, X, reticle, square, diamond, triangle or dot aim points, filled option, speed rotation, pulse to system audio, and hide the default cursor.
- **Tile outlines** (`tc_outline*`) - per-type outlines for solid, freeze, unfreeze, kill and tele tiles with own width/color/gradient, a scrolling global gradient, alpha, entities-only mode, and pulsate-to-system-audio with a process exclusion list. Plus an outline under the cursor (`fc_outline_under_cursor*`).
- **Tile entry animations** (`fc_tile_animations*`) - tiles glitch, fade or place in as they enter the camera.
- **World helpers** - moving tiles in entities (`tc_moving_tiles_entities`), platform tiles while spectating (`fc_platform_render*`), teleporter links drawn as connecting lines (`fc_tele_links`), death tracker markers (`fc_death_tracker*`), practice tags at practice-command positions (`fc_practice_tag*`), center lines, and weather and atmosphere - snow, rain, fireflies, dust, leaves and sakura (`fc_weather`, `fc_atmosphere`, `fc_ambient_dust`).
- **Vignette** (`fc_vignette*`) and **3D lyrics** (`fc_lyrics*`) - current song lyrics drawn as drifting gold-glitter extruded text in-world, from online fetch, cache or local `.lrc` files, with beat pulse.
- **Raycast 3D sound** (`fc_raycast_sounds*`) - walls muffle positional sounds, echo in enclosed spaces, blocked teammates muted.
- **Ghost tools** - show others' ghosts, swap ghosts, hide frozen ghosts, predicted/unpredicted ghost alpha, and ghosts rendered as circles.

### Practice and tools

- **Fast Practice** - ESC menu button or `fast_practice_toggle`. Runs a local practice world where `/practice` commands (teleport, weapons, invincible, collision toggles, rescue) execute instantly client-side, with kill-to-anchor reset, main and dummy ghosts, simulated pickups/doors and **10 bookmark slots** (`fast_practice_bookmark_save/load <slot>`). Auto-sends `/practice` for the dummy with `fc_practice_auto_dummy`.
- **Utility commands** - `calc <expr>`, `airrescue`, `teleport_info`, `tc_random_player`, `spec_id`, `emote_cycle`, `tc_reload_textures`, `mumble_reconnect`, plus the mumble positional voice link.
- **Mod tools** (RCON authed) - point-and-shoot command (`tc_mod_weapon`) and hide own chat bubbles (`tc_hide_chat_bubbles`).
- **ChaiScript scripting** - `chai [scriptname] [args]` runs ChaiScript from your config dir with `print`, `exec`, `state(...)`, `include()`, math and regex modules.
- **Editor envelope help** (`fc_editor_envelope_help`) - quick-start hints, richer tooltips and a live time-scrub preview bar in the map editor.

### Casino

Settings - Fusion - Games, or the `fc_casino` command. Persistent credit balance (starts at 1000, daily +500 bonus, lifetime wagered/won/biggest-win stats) across 12 games: Slots, Wheel of Fortune, Blackjack (hit/stand/double/split/surrender), Caribbean Stud poker, Hi-Lo streak, Dragon Tiger, Craps, Sic Bo, Lottery, Crash (cash-out), Mines, and Dice over/under.

### Quick command reference

```
fc_casino
fast_practice_toggle
fast_practice_bookmark_save <slot> / fast_practice_bookmark_load <slot>
+bindwheel / +bindwheel_execute_hover
add_bindwheel / remove_bindwheel / delete_all_bindwheel_binds
bindchat / bindchats / unbindchat / unbindchatall / bindchatdefaults
war_name / war_clan / remove_war_name / remove_war_clan (+ _index variants)
friend / unfriend / update_heart_type / add_heart_entry
add_profile
tc_find_player / tc_find_skin / tc_copy_skin / tc_copy_color / tc_backup_player_profile
tc_tracker_add / tc_tracker_remove / tc_tracker_reset
tc_goto_tele_cursor / tc_goto_finish_cursor
tc_random_player / spec_id / emote_cycle / calc / airrescue / teleport_info
tc_weaponanim / tc_weaponanim_twirl / tc_weaponanim_toss / tc_weaponanim_combo
+bg_draw / +bg_draw_erase / bg_draw_reset / bg_draw_save / bg_draw_load
hud_layout_set
chai <script> [args...]
```

Chat commands: `!sendpos`, `!hours [name]`, `!findhours [name]`, `!startteam <n>`, plus the chat binds listed above.

### Settings layout

- **DDNet** - Language, General, Player, Tee, Appearance, Controls, Graphics, Sound, DDNet, Credits (standard upstream pages, with Fusion additions such as Frame Generation, dummy gameskin, tele links and mute-others-sounds).
- **TClient** - Settings, Bind Wheel, War List, Chat Binds, Status Bar, Info.
- **Fusion** - Settings, Friendlist, Chat Logs, Games, Info.
- **Profiles** and **Configs** - skin profiles, and a browser for all settings with domain filters, modified-only and compact-list views.
