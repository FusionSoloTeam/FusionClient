// This file can be included several times.

#ifndef MACRO_CONFIG_INT
#error "Do not include this file directly, use config_variables.h instead"
#endif

MACRO_CONFIG_INT(FcCustomClients, fc_custom_clients, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show custom client icons")
MACRO_CONFIG_INT(FcCustomClientsShare, fc_custom_clients_share, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Send your own client id to other players (disable to stay undetectable)")
MACRO_CONFIG_INT(FcCustomClientsDetect, fc_custom_clients_detect, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Detect custom clients of other players")

MACRO_CONFIG_INT(FcCustomClientsScoreboard, fc_custom_clients_scoreboard, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show custom client icons on the scoreboard")
MACRO_CONFIG_INT(FcCustomClientsNamePlates, fc_custom_clients_nameplates, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show custom client icons next to player name plates")
MACRO_CONFIG_INT(FcCustomClientsOwn, fc_custom_clients_own, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show the custom client icon for your own tee as well")
MACRO_CONFIG_INT(FcCustomClientsColor, fc_custom_clients_color, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Tint custom client icons with the tee colors")
MACRO_CONFIG_INT(FcCustomClientsBestClient, fc_custom_clients_bestclient, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Detect BestClient users via its public user list (contacts an external server)")

MACRO_CONFIG_INT(FcCoord, fc_coord, 3, 0, 3, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show the tee's X-coordinate fraction above nameplates (wall+arrow at .44/.53): 0=none, 1=others, 2=own, 3=all")
MACRO_CONFIG_INT(FcCoordSize, fc_coord_size, 100, 20, 300, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Size in percent of the coordinate indicator drawn above nameplates")

MACRO_CONFIG_INT(FcCinematicCamEnable, fc_cinematic_cam_enable, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Enable cinematic ease-in/out of the camera when panning in spectate")
MACRO_CONFIG_INT(FcCinematicCam, fc_cinematic_cam, 50, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cinematic ease-in/out of the camera when panning in spectate (0=off, higher=smoother, slower)")

MACRO_CONFIG_INT(FcSkinGradient, fc_skin_gradient, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Animated glowing gradient on tee skins")
MACRO_CONFIG_COL(FcSkinGradientColor1, fc_skin_gradient_color1, 0xBEA880FF, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Skin gradient color 1")
MACRO_CONFIG_COL(FcSkinGradientColor2, fc_skin_gradient_color2, 0xCBFFB0FF, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Skin gradient color 2")
MACRO_CONFIG_INT(FcSkinGradientMode, fc_skin_gradient_mode, 0, 0, 3, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Skin gradient direction (0 = diagonal, 1 = vertical, 2 = horizontal, 3 = radial)")
MACRO_CONFIG_INT(FcSkinGradientSpeed, fc_skin_gradient_speed, 100, 10, 400, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Skin gradient animation speed")
MACRO_CONFIG_INT(FcSkinGradientBands, fc_skin_gradient_bands, 2, 1, 6, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Skin gradient band count")
MACRO_CONFIG_INT(FcSkinGradientIntensity, fc_skin_gradient_intensity, 60, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Skin gradient color strength")
MACRO_CONFIG_INT(FcSkinGradientGlow, fc_skin_gradient_glow, 45, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Skin gradient glow strength")
MACRO_CONFIG_INT(FcSkinGradientOthers, fc_skin_gradient_others, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Apply the skin gradient to other players too")
MACRO_CONFIG_INT(FcSkinGradientFeet, fc_skin_gradient_feet, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Apply the skin gradient to the tee feet as well as the body")

MACRO_CONFIG_INT(FcAnimatedAssets, fc_animated_assets, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Animate .gif files dropped into the skins and assets folders")
MACRO_CONFIG_INT(FcAnimatedAssetsFps, fc_animated_assets_fps, 15, 1, 60, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Maximum frames per second used to upload animated assets")
MACRO_CONFIG_INT(FcAnimatedAssetsSpeed, fc_animated_assets_speed, 100, 10, 400, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Animated assets playback speed in percent")
MACRO_CONFIG_INT(FcAnimatedAssetsGame, fc_animated_assets_game, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Animate game, particles, emoticons, hud and extras assets loaded from .gif files")
MACRO_CONFIG_INT(FcAnimatedAssetsVideoAlpha, fc_animated_assets_video_alpha, 1, 0, 2, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Alpha key for video assets: 0 = opaque, 1 = treat black as transparent, 2 = treat white as transparent")
MACRO_CONFIG_INT(FcAnimatedAssetsVideoFrames, fc_animated_assets_video_frames, 64, 1, 240, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Maximum number of frames decoded from a video asset")

MACRO_CONFIG_INT(FcOutlineUnderCursor, fc_outline_under_cursor, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Outline the tile the cursor is aiming at in-game")
MACRO_CONFIG_COL(FcOutlineUnderCursorColor, fc_outline_under_cursor_color, 0xFFFFFFFF, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Color of the tile outline under the cursor")
MACRO_CONFIG_INT(FcOutlineUnderCursorWidth, fc_outline_under_cursor_width, 2, 1, 8, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Thickness of the tile outline under the cursor")

MACRO_CONFIG_INT(FcTileAnimations, fc_tile_animations, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Animate tiles when they enter the camera")
MACRO_CONFIG_INT(FcTileAnimationMode, fc_tile_animation_mode, 1, 0, 2, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Tile entry animation (0 = glitched entities, 1 = fade, 2 = placing)")
MACRO_CONFIG_INT(FcTileAnimationSpeed, fc_tile_animation_speed, 100, 10, 400, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Tile entry animation speed in percent")
MACRO_CONFIG_INT(FcTileAnimationPlacingDistance, fc_tile_animation_placing_distance, 6, 1, 16, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Tile placing animation distance in tiles")
MACRO_CONFIG_INT(FcTileAnimationGlitchInterval, fc_tile_animation_glitch_interval, 45, 10, 250, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Entity glitch animation frame interval in milliseconds")

MACRO_CONFIG_INT(FcAboveBelowWallCheck, fc_above_below_wall_check, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Only show the above/below player indicator when no wall is between you and the player")

MACRO_CONFIG_INT(FcChatLog, fc_chat_log, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Save chat messages to chatlog/ and delete logs older than a week")

MACRO_CONFIG_INT(FcScoreboardGradientTeams, fc_scoreboard_gradient_teams, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Draw scoreboard team blocks and team titles with a gradient")
MACRO_CONFIG_INT(FcScoreboardSort, fc_scoreboard_sort, 0, 0, 2, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Scoreboard sorting (0 = off, 1 = friends first, 2 = friends first and war last)")

MACRO_CONFIG_INT(FcChatSpecClick, fc_chat_spec_click, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Click a chat line asking for a spectate to spectate that player")

MACRO_CONFIG_INT(FcSendPosMarkers, fc_sendpos_markers, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show positions shared by other Fusion clients with !sendpos")
MACRO_CONFIG_INT(FcSendPosTime, fc_sendpos_time, 10, 1, 60, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Seconds a shared position marker stays visible")

MACRO_CONFIG_INT(FcDeathTracker, fc_death_tracker, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show where tees died on the map");
MACRO_CONFIG_INT(FcDeathTrackerOthers, fc_death_tracker_others, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Also mark the deaths of other players (0 = only your own tees)");
MACRO_CONFIG_INT(FcDeathTrackerTime, fc_death_tracker_time, 60, 1, 600, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Seconds a death marker stays visible");
MACRO_CONFIG_INT(FcDeathTrackerMax, fc_death_tracker_max, 32, 1, 128, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Maximum number of death markers kept on the map");
MACRO_CONFIG_COL(FcDeathTrackerColor, fc_death_tracker_color, 0xE8564FFF, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Color of the death markers");

MACRO_CONFIG_STR(FcDummyGameSkin, fc_dummy_gameskin, 50, "", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Gameskin used for your own dummy (empty = same as cl_asset_game)");

MACRO_CONFIG_INT(FcModernUi, fc_modern_ui, 0, 0, 2, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Modern UI variant (0 = classic, 1 = dark, 2 = white)")
MACRO_CONFIG_INT(FcModernUiPanelAlpha, fc_modern_ui_panel_alpha, 65, 10, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Modern UI panel and button translucency in percent")
MACRO_CONFIG_INT(FcModernUiAnim, fc_modern_ui_anim, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Modern UI animations (hover, split, transitions, startup window)")

MACRO_CONFIG_INT(FcEditorEnvelopeHelp, fc_editor_envelope_help, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Map editor envelopes: quick-start hints, richer tooltips and a live time-scrub preview bar")

MACRO_CONFIG_INT(FcFusionAmount, fc_fusion_amount, 20, 1, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Fusion input: how many milliseconds the tee is predicted ahead")
MACRO_CONFIG_INT(FcFusionSmoothing, fc_fusion_smoothing, 50, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Fusion input: how slowly the ahead-offset eases in and out (0 = instant, higher = slower)")

MACRO_CONFIG_INT(FcLagSmooth, fc_lag_smooth, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Smooth the own/dummy tee when it teleports after a packet-loss stall instead of snapping to the server position")
MACRO_CONFIG_INT(FcLagSmoothStall, fc_lag_smooth_stall, 120, 30, 1000, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Lag smoothing: how long (ms) without a new game tick before a stall is considered to have happened")
MACRO_CONFIG_INT(FcLagSmoothTime, fc_lag_smooth_time, 250, 50, 1000, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Lag smoothing: how long (ms) to ease the tee from its last shown position to the server position after a stall")
MACRO_CONFIG_INT(FcLagSmoothThreshold, fc_lag_smooth_threshold, 32, 4, 200, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Lag smoothing: minimum position jump (world units) on stall recovery to treat as a teleport worth smoothing")
MACRO_CONFIG_INT(FcLagSmoothExtrap, fc_lag_smooth_extrap, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Lag smoothing: while stalled and the tee has frozen, glide it forward on its last velocity")

MACRO_CONFIG_INT(FcCrosshair, fc_crosshair, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Draw a dynamic crosshair at your aim point")
MACRO_CONFIG_INT(FcCrosshairShape, fc_crosshair_shape, 1, 0, 7, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Dynamic crosshair shape (0 = ring, 1 = cross, 2 = X, 3 = reticle, 4 = square, 5 = diamond, 6 = triangle, 7 = dot)")
MACRO_CONFIG_INT(FcCrosshairFilled, fc_crosshair_filled, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Fill the polygon crosshair shapes (ring, square, diamond, triangle) solid instead of outlining them")
MACRO_CONFIG_COL(FcCrosshairColor, fc_crosshair_color, 0xFFFFFFFF, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Dynamic crosshair color")
MACRO_CONFIG_INT(FcCrosshairSize, fc_crosshair_size, 80, 8, 600, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Dynamic crosshair size (world units, your tee is ~64)")
MACRO_CONFIG_INT(FcCrosshairThickness, fc_crosshair_thickness, 8, 1, 80, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Dynamic crosshair line thickness (world units)")
MACRO_CONFIG_INT(FcCrosshairGap, fc_crosshair_gap, 16, 0, 200, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Dynamic crosshair center gap (world units)")
MACRO_CONFIG_INT(FcCrosshairRotate, fc_crosshair_rotate, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Rotate the dynamic crosshair with your tee speed")
MACRO_CONFIG_INT(FcCrosshairRotateSpeed, fc_crosshair_rotate_speed, 200, 0, 1000, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Dynamic crosshair rotation speed as a percentage of tee speed")
MACRO_CONFIG_INT(FcCrosshairPulse, fc_crosshair_pulse, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Pulse the dynamic crosshair to system audio (like tile outline pulsation)")
MACRO_CONFIG_INT(FcCrosshairPulseStrength, fc_crosshair_pulse_strength, 50, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Dynamic crosshair pulse strength")
MACRO_CONFIG_INT(FcCrosshairHideDefault, fc_crosshair_hide_default, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Hide the default weapon cursor sprite while the dynamic crosshair is on")

MACRO_CONFIG_INT(FcCelestial, fc_celestial_enabled, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "golden eclipse halo, crimson wings and rising embers")
MACRO_CONFIG_INT(FcCelestialHalo, fc_celestial_halo, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "golden eclipse halo")
MACRO_CONFIG_INT(FcCelestialWings, fc_celestial_wings, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "crimson feathered wings")
MACRO_CONFIG_INT(FcCelestialParticles, fc_celestial_particles, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "rising embers, sparks and petals")
MACRO_CONFIG_INT(FcCelestialDummy, fc_celestial_dummy, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "show it on your dummy tee")
MACRO_CONFIG_INT(FcCelestialHaloSize, fc_celestial_halo_size, 100, 50, 250, CFGFLAG_CLIENT | CFGFLAG_SAVE, "halo size in percent")
MACRO_CONFIG_INT(FcCelestialWingScale, fc_celestial_wing_scale, 100, 50, 250, CFGFLAG_CLIENT | CFGFLAG_SAVE, "wing size in percent")
MACRO_CONFIG_INT(FcCelestialGlow, fc_celestial_glow_strength, 100, 0, 200, CFGFLAG_CLIENT | CFGFLAG_SAVE, "glow and haze strength")
MACRO_CONFIG_INT(FcCelestialAnim, fc_celestial_animation_intensity, 100, 0, 200, CFGFLAG_CLIENT | CFGFLAG_SAVE, "animation intensity")
MACRO_CONFIG_INT(FcCelestialDensity, fc_celestial_particle_density, 100, 0, 300, CFGFLAG_CLIENT | CFGFLAG_SAVE, "particle density")
MACRO_CONFIG_INT(FcCelestialHaloFollow, fc_celestial_halo_follow, 55, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "halo follow speed, lower makes the halo trail behind your tee")
MACRO_CONFIG_INT(FcWingsType, fc_wings_type, 0, 0, 3, CFGFLAG_CLIENT | CFGFLAG_SAVE, "wing style: 0=crimson, 1=dragon, 2=void, 3=angel")
MACRO_CONFIG_COL(FcHaloColor, fc_halo_color, 0xFF1FFFB5, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "halo color")
MACRO_CONFIG_INT(FcWingsRotate, fc_wings_rotate, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "rotate wings based on velocity")
MACRO_CONFIG_INT(FcWingsHeight, fc_wings_height, 12, 0, 60, CFGFLAG_CLIENT | CFGFLAG_SAVE, "vertical offset of the wings above the tee in pixels")

MACRO_CONFIG_INT(FcBlackFrost, fc_black_frost_enabled, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "ice shards flying around your tee on unpredictable paths")
MACRO_CONFIG_INT(FcBlackFrostShards, fc_black_frost_shards, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "flying ice shards")
MACRO_CONFIG_INT(FcBlackFrostParticles, fc_black_frost_particles, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "small drifting frost motes")
MACRO_CONFIG_INT(FcBlackFrostDummy, fc_black_frost_dummy, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "show the effect on your dummy tee")
MACRO_CONFIG_INT(FcBlackFrostScale, fc_black_frost_scale, 100, 50, 250, CFGFLAG_CLIENT | CFGFLAG_SAVE, "overall effect size in percent")
MACRO_CONFIG_INT(FcBlackFrostGlow, fc_black_frost_glow, 100, 0, 200, CFGFLAG_CLIENT | CFGFLAG_SAVE, "icy glow strength in percent")
MACRO_CONFIG_INT(FcBlackFrostAnim, fc_black_frost_animation, 100, 0, 200, CFGFLAG_CLIENT | CFGFLAG_SAVE, "animation intensity in percent")
MACRO_CONFIG_INT(FcBlackFrostDensity, fc_black_frost_particle_density, 100, 0, 300, CFGFLAG_CLIENT | CFGFLAG_SAVE, "particle density in percent")
MACRO_CONFIG_INT(FcBlackFrostRadiusMin, fc_black_frost_radius_min, 18, 0, 400, CFGFLAG_CLIENT | CFGFLAG_SAVE, "minimum distance from your tee")
MACRO_CONFIG_INT(FcBlackFrostRadiusMax, fc_black_frost_radius_max, 52, 0, 400, CFGFLAG_CLIENT | CFGFLAG_SAVE, "maximum distance from your tee")
MACRO_CONFIG_INT(FcCasinoCredits, fc_casino_credits, 1000, 0, 1000000000, CFGFLAG_CLIENT | CFGFLAG_SAVE, "credit balance")
MACRO_CONFIG_INT(FcCasinoLastDaily, fc_casino_last_daily, 0, 0, 2147483647, CFGFLAG_CLIENT | CFGFLAG_SAVE, "unix timestamp of the last collected daily bonus")
MACRO_CONFIG_STR(FcCasinoDailyStamp, fc_casino_daily_stamp, 65, "", CFGFLAG_CLIENT | CFGFLAG_SAVE, "integrity stamp tying the last daily claim to this config")
MACRO_CONFIG_INT(FcCasinoTotalWagered, fc_casino_total_wagered, 0, 0, 1000000000, CFGFLAG_CLIENT | CFGFLAG_SAVE, "lifetime wagered credits")
MACRO_CONFIG_INT(FcCasinoTotalWon, fc_casino_total_won, 0, 0, 1000000000, CFGFLAG_CLIENT | CFGFLAG_SAVE, "lifetime won credits")
MACRO_CONFIG_INT(FcCasinoBiggestWin, fc_casino_biggest_win, 0, 0, 1000000000, CFGFLAG_CLIENT | CFGFLAG_SAVE, "biggest single win")
MACRO_CONFIG_INT(FcUwuChat, fc_uwu_chat_enabled, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "rewrite outgoing chat messages with stutters, pet words and soft signs")
MACRO_CONFIG_INT(FcUwuChatTeam, fc_uwu_chat_team, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "also rewrite team chat")
MACRO_CONFIG_INT(FcUwuChatSoftSign, fc_uwu_chat_soft_sign, 70, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "chance to append a soft sign to words ending in a consonant")
MACRO_CONFIG_INT(FcUwuChatWords, fc_uwu_chat_words, 25, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "chance to insert a pet word at each gap between words")
MACRO_CONFIG_INT(FcUwuChatEmotes, fc_uwu_chat_emotes, 50, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "chance to attach an emote to inserted words")
MACRO_CONFIG_INT(FcUwuChatEnd, fc_uwu_chat_end, 35, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "chance to attach an emote at the end of the message")
MACRO_CONFIG_INT(FcUwuChatStutter, fc_uwu_chat_stutter, 20, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "chance to stutter the first letter of a word")
MACRO_CONFIG_INT(FcUwuChatDouble, fc_uwu_chat_double, 15, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "chance to duplicate a random letter inside a word")
MACRO_CONFIG_INT(FcUwuChatVowels, fc_uwu_chat_vowels, 15, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "chance to shift vowels")
MACRO_CONFIG_INT(FcUwuChatConsonants, fc_uwu_chat_consonants, 20, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "chance to shift consonants")
MACRO_CONFIG_STR(FcUwuChatWordList, fc_uwu_chat_word_list, 384, "котенок зая зай коть милаша заюшь няша няшка пупсик мурр мхх мг бака охае милашка лучик солнышко зайчик золотце пушистик господин госпожа любимка", CFGFLAG_CLIENT | CFGFLAG_SAVE, "words inserted into the message (space or comma separated)")
MACRO_CONFIG_STR(FcUwuChatEmoteList, fc_uwu_chat_emote_list, 128, ">w< >< ^^ uwu UwU oWo owo c: ) ~ ! ...", CFGFLAG_CLIENT | CFGFLAG_SAVE, "emotes attached to inserted words and the message end (space or comma separated)")

MACRO_CONFIG_INT(FcTentacles, fc_tentacles, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Living tentacles growing out of your tee")
MACRO_CONFIG_INT(FcTentaclesCount, fc_tentacles_count, 6, 1, 16, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Number of tentacles")
MACRO_CONFIG_INT(FcTentaclesLength, fc_tentacles_length, 0, 0, 1000, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Maximum tentacle reach (0 = your current hook length)")
MACRO_CONFIG_INT(FcTentaclesSize, fc_tentacles_size, 100, 20, 300, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Tentacle thickness in percent")
MACRO_CONFIG_INT(FcTentaclesSpeed, fc_tentacles_speed, 100, 10, 400, CFGFLAG_CLIENT | CFGFLAG_SAVE, "How fast tentacles travel to their target")
MACRO_CONFIG_INT(FcTentaclesIdleSpeed, fc_tentacles_idle_speed, 100, 10, 400, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Idle writhe animation speed")
MACRO_CONFIG_INT(FcTentaclesHideHook, fc_tentacles_hide_hook, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Hide the hook rope while the tentacles are shown")
MACRO_CONFIG_INT(FcTentaclesTeeColor, fc_tentacles_tee_color, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Tint the tentacles with your tee colors instead of the tentacle palette")
MACRO_CONFIG_COL(FcTentaclesColor1, fc_tentacles_color1, 0xC3BF52FF, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Tentacle body color at the root")
MACRO_CONFIG_COL(FcTentaclesColor2, fc_tentacles_color2, 0xCA9EA8FF, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Tentacle color toward the tip")

MACRO_CONFIG_INT(FcInteractivePet, fc_interactive_pet, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Interactive pet that flies around your tee")
MACRO_CONFIG_INT(FcInteractivePetSize, fc_interactive_pet_size, 100, 20, 400, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Interactive pet size in percent")
MACRO_CONFIG_INT(FcInteractivePetSpeed, fc_interactive_pet_speed, 100, 10, 400, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Interactive pet flight speed in percent")
MACRO_CONFIG_INT(FcInteractivePetJelly, fc_interactive_pet_jelly, 100, 0, 300, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Interactive pet jelly wobble in percent")
MACRO_CONFIG_INT(FcInteractivePetSpeak, fc_interactive_pet_speak, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Interactive pet speech bubbles and expressions")
MACRO_CONFIG_INT(FcInteractivePetHitbox, fc_interactive_pet_hitbox, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Interactive pet collides with other players")
