// This file can be included several times.

#ifndef MACRO_CONFIG_INT
#error "The config macros must be defined"
#define MACRO_CONFIG_INT(Tcme, ScriptName, Def, Min, Max, Save, Desc) ;
#define MACRO_CONFIG_COL(Tcme, ScriptName, Def, Save, Desc) ;
#define MACRO_CONFIG_STR(Tcme, ScriptName, Len, Def, Save, Desc) ;
#endif

#if defined(CONF_FAMILY_WINDOWS)
MACRO_CONFIG_INT(TcAllowAnyRes, tc_allow_any_res, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Whether to allow any resolution in game when zoom is allowed (buggy on Windows)")
#else
MACRO_CONFIG_INT(TcAllowAnyRes, tc_allow_any_res, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Whether to allow any resolution in game when zoom is allowed (buggy on Windows)")
#endif

MACRO_CONFIG_INT(TcWindowFormat, tc_window_format, 6, 0, 6, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Game world stretch preset (6=native). Format (0=custom, 1=4:3, 2=3:4, 3=16:9, 4=21:9, 5=32:9)")
MACRO_CONFIG_INT(TcWindowCustomWidth, tc_window_custom_width, 1280, 640, 7680, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Custom window width")
MACRO_CONFIG_INT(TcWindowCustomHeight, tc_window_custom_height, 720, 480, 4320, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Custom window height")
MACRO_CONFIG_INT(EroChat, ero_chat, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Use Ero Chat+ instead of Classic")
MACRO_CONFIG_INT(EroChatAnchor, ero_chat_anchor, 2, 0, 3, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero Chat+ anchor: top left, top right, bottom left, bottom right")
MACRO_CONFIG_INT(EroChatX, ero_chat_x, 0, 0, 4096, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Horizontal offset from the chat anchor")
MACRO_CONFIG_INT(EroChatY, ero_chat_y, 28, 0, 600, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Vertical offset from the chat anchor")
MACRO_CONFIG_INT(EroChatWidth, ero_chat_width, 340, 120, 1200, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero Chat+ width in UI units")
MACRO_CONFIG_INT(EroChatHeight, ero_chat_height, 180, 90, 570, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero Chat+ height in UI units")
MACRO_CONFIG_INT(EroChatFont, ero_chat_font, 12, 8, 24, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero Chat+ font size in UI units")
MACRO_CONFIG_INT(EroPresence, ero_presence, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Opt in to Ero Presence")
MACRO_CONFIG_INT(EroPresenceNames, ero_presence_names, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero Presence nameplate marks")
MACRO_CONFIG_INT(EroHomeEffects, ero_home_effects, 70, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Home environment animation intensity")
MACRO_CONFIG_INT(EroBgEffect, ero_bg_effect, 0, 0, 6, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Menu scenery Effect")
MACRO_CONFIG_INT(EroBgSpeed, ero_bg_speed, 100, 10, 200, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Menu scenery Speed")
MACRO_CONFIG_INT(EroBgAlpha, ero_bg_alpha, 65, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Menu scenery Alpha")
MACRO_CONFIG_INT(EroBgLight, ero_bg_light, 100, 10, 150, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Menu scenery Light")
MACRO_CONFIG_INT(EroBgShade, ero_bg_shade, 0, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Menu scenery Shade")
MACRO_CONFIG_INT(EroBgOpacity, ero_bg_opacity, 100, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Menu scenery Opacity")
MACRO_CONFIG_INT(EroBgZoom, ero_bg_zoom, 100, 50, 200, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Menu scenery Zoom")
MACRO_CONFIG_INT(EroBgX, ero_bg_x, 50, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Menu scenery X")
MACRO_CONFIG_INT(EroBgY, ero_bg_y, 50, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Menu scenery Y")
MACRO_CONFIG_INT(EroBgFit, ero_bg_fit, 0, 0, 2, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Menu scenery Fit")
MACRO_CONFIG_STR(EroImage0, ero_image_0, 96, "", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Imported background name and transform")
MACRO_CONFIG_STR(EroImage1, ero_image_1, 96, "", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Imported background name and transform")
MACRO_CONFIG_STR(EroImage2, ero_image_2, 96, "", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Imported background name and transform")
MACRO_CONFIG_STR(EroImage3, ero_image_3, 96, "", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Imported background name and transform")
MACRO_CONFIG_INT(EroReconnect, ero_reconnect, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Retry after local timeouts")
MACRO_CONFIG_INT(EroRetryDelay, ero_retry_delay, 5, 1, 60, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Seconds between retries")
MACRO_CONFIG_INT(EroRetryLimit, ero_retry_limit, 3, 1, 10, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Maximum reconnect attempts")
MACRO_CONFIG_INT(EroConnectSounds, ero_connect_sounds, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Connect+ interface sounds")
MACRO_CONFIG_INT(EroUiVolume, ero_ui_volume, 30, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero interface volume")
MACRO_CONFIG_INT(EroUiCategories, ero_ui_categories, 127, 0, 127, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero UI sound category mask")
MACRO_CONFIG_INT(EroUiClicks, ero_ui_clicks, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Play button feedback")
MACRO_CONFIG_INT(EroUiAlerts, ero_ui_alerts, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Allow module alerts")
MACRO_CONFIG_INT(EroUiMute, ero_ui_mute, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Mute Ero UI")
MACRO_CONFIG_INT(EroGuideSeen, ero_guide_seen, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Guide introduction seen")
MACRO_CONFIG_INT(EroWidgetFramesEnabled, ero_widget_frames_enabled, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetFramesEnabled")
MACRO_CONFIG_INT(EroWidgetFramesX, ero_widget_frames_x, 97, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetFramesX")
MACRO_CONFIG_INT(EroWidgetFramesY, ero_widget_frames_y, 5, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetFramesY")
MACRO_CONFIG_INT(EroWidgetFramesScale, ero_widget_frames_scale, 100, 50, 200, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetFramesScale")
MACRO_CONFIG_INT(EroWidgetFramesOpacity, ero_widget_frames_opacity, 100, 10, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetFramesOpacity")
MACRO_CONFIG_INT(EroWidgetFramesColor, ero_widget_frames_color, 0, 0, 5, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetFramesColor")
MACRO_CONFIG_INT(EroWidgetFramesStyle, ero_widget_frames_style, 1, 0, 2, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetFramesStyle")
MACRO_CONFIG_INT(EroWidgetPredictionEnabled, ero_widget_prediction_enabled, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetPredictionEnabled")
MACRO_CONFIG_INT(EroWidgetPredictionX, ero_widget_prediction_x, 97, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetPredictionX")
MACRO_CONFIG_INT(EroWidgetPredictionY, ero_widget_prediction_y, 12, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetPredictionY")
MACRO_CONFIG_INT(EroWidgetPredictionScale, ero_widget_prediction_scale, 100, 50, 200, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetPredictionScale")
MACRO_CONFIG_INT(EroWidgetPredictionOpacity, ero_widget_prediction_opacity, 100, 10, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetPredictionOpacity")
MACRO_CONFIG_INT(EroWidgetPredictionColor, ero_widget_prediction_color, 0, 0, 5, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetPredictionColor")
MACRO_CONFIG_INT(EroWidgetPredictionStyle, ero_widget_prediction_style, 1, 0, 2, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetPredictionStyle")
MACRO_CONFIG_INT(EroWidgetPingEnabled, ero_widget_ping_enabled, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetPingEnabled")
MACRO_CONFIG_INT(EroWidgetPingX, ero_widget_ping_x, 97, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetPingX")
MACRO_CONFIG_INT(EroWidgetPingY, ero_widget_ping_y, 19, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetPingY")
MACRO_CONFIG_INT(EroWidgetPingScale, ero_widget_ping_scale, 100, 50, 200, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetPingScale")
MACRO_CONFIG_INT(EroWidgetPingOpacity, ero_widget_ping_opacity, 100, 10, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetPingOpacity")
MACRO_CONFIG_INT(EroWidgetPingColor, ero_widget_ping_color, 0, 0, 5, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetPingColor")
MACRO_CONFIG_INT(EroWidgetPingStyle, ero_widget_ping_style, 1, 0, 2, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetPingStyle")
MACRO_CONFIG_INT(EroWidgetCoordsEnabled, ero_widget_coords_enabled, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetCoordsEnabled")
MACRO_CONFIG_INT(EroWidgetCoordsX, ero_widget_coords_x, 97, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetCoordsX")
MACRO_CONFIG_INT(EroWidgetCoordsY, ero_widget_coords_y, 26, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetCoordsY")
MACRO_CONFIG_INT(EroWidgetCoordsScale, ero_widget_coords_scale, 100, 50, 200, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetCoordsScale")
MACRO_CONFIG_INT(EroWidgetCoordsOpacity, ero_widget_coords_opacity, 100, 10, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetCoordsOpacity")
MACRO_CONFIG_INT(EroWidgetCoordsColor, ero_widget_coords_color, 0, 0, 5, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetCoordsColor")
MACRO_CONFIG_INT(EroWidgetCoordsStyle, ero_widget_coords_style, 1, 0, 2, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetCoordsStyle")
MACRO_CONFIG_INT(EroWidgetClockEnabled, ero_widget_clock_enabled, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetClockEnabled")
MACRO_CONFIG_INT(EroWidgetClockX, ero_widget_clock_x, 50, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetClockX")
MACRO_CONFIG_INT(EroWidgetClockY, ero_widget_clock_y, 3, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetClockY")
MACRO_CONFIG_INT(EroWidgetClockScale, ero_widget_clock_scale, 100, 50, 200, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetClockScale")
MACRO_CONFIG_INT(EroWidgetClockOpacity, ero_widget_clock_opacity, 100, 10, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetClockOpacity")
MACRO_CONFIG_INT(EroWidgetClockColor, ero_widget_clock_color, 0, 0, 5, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetClockColor")
MACRO_CONFIG_INT(EroWidgetClockStyle, ero_widget_clock_style, 1, 0, 2, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetClockStyle")
MACRO_CONFIG_INT(EroWidgetEstimateEnabled, ero_widget_estimate_enabled, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetEstimateEnabled")
MACRO_CONFIG_INT(EroWidgetEstimateX, ero_widget_estimate_x, 50, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetEstimateX")
MACRO_CONFIG_INT(EroWidgetEstimateY, ero_widget_estimate_y, 10, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetEstimateY")
MACRO_CONFIG_INT(EroWidgetEstimateScale, ero_widget_estimate_scale, 100, 50, 200, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetEstimateScale")
MACRO_CONFIG_INT(EroWidgetEstimateOpacity, ero_widget_estimate_opacity, 100, 10, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetEstimateOpacity")
MACRO_CONFIG_INT(EroWidgetEstimateColor, ero_widget_estimate_color, 0, 0, 5, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetEstimateColor")
MACRO_CONFIG_INT(EroWidgetEstimateStyle, ero_widget_estimate_style, 1, 0, 2, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetEstimateStyle")
MACRO_CONFIG_INT(EroMenuLogo, ero_menu_logo, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero MenuLogo")
MACRO_CONFIG_INT(EroTabClock, ero_tab_clock, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero TabClock")
MACRO_CONFIG_INT(EroMentionFlash, ero_mention_flash, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero MentionFlash")
MACRO_CONFIG_INT(EroMentionMark, ero_mention_mark, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero MentionMark")
MACRO_CONFIG_INT(EroTimeoutAlert, ero_timeout_alert, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero TimeoutAlert")
MACRO_CONFIG_INT(EroDesktopAlerts, ero_desktop_alerts, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Windows alerts when minimized")
MACRO_CONFIG_INT(EroHudSeen, ero_hud_seen, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "HUD Studio introduction seen")
MACRO_CONFIG_INT(EroTeamHud, ero_team_hud, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Team+ Hud")
MACRO_CONFIG_INT(EroTeamNotices, ero_team_notices, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Team+ Notices")
MACRO_CONFIG_INT(EroTeamSecondary, ero_team_secondary, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Team+ Secondary")
MACRO_CONFIG_INT(EroTeamSounds, ero_team_sounds, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Team+ Sounds")
MACRO_CONFIG_INT(EroTeamColor, ero_team_color, 0, 0, 5, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Team HUD Color")
MACRO_CONFIG_INT(EroTeamStyle, ero_team_style, 1, 0, 2, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Team HUD Style")
MACRO_CONFIG_INT(EroTeamX, ero_team_x, 2, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Team+ X")
MACRO_CONFIG_INT(EroTeamY, ero_team_y, 43, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Team+ Y")
MACRO_CONFIG_INT(EroTeamScale, ero_team_scale, 100, 70, 160, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Team+ Scale")
MACRO_CONFIG_INT(EroTeamOpacity, ero_team_opacity, 87, 15, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Team+ Opacity")
MACRO_CONFIG_INT(EroTeamRows, ero_team_rows, 6, 2, 12, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Team+ Rows")
MACRO_CONFIG_STR(EroTeamMsg1, ero_team_msg1, 128, "Ready!", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Team+ message 1")
MACRO_CONFIG_STR(EroTeamMsg2, ero_team_msg2, 128, "Wait, please", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Team+ message 2")
MACRO_CONFIG_STR(EroTeamMsg3, ero_team_msg3, 128, "Need help!", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Team+ message 3")
MACRO_CONFIG_STR(EroTeamMsg4, ero_team_msg4, 128, "Go ahead!", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Team+ message 4")
MACRO_CONFIG_INT(EroInputMode, ero_input_mode, 0, 0, 4, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Input+ profile: Classic, Fast, Smooth, Adaptive, Custom")
MACRO_CONFIG_INT(EroInputHook, ero_input_hook, 5, 0, 25, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Custom hook debounce in ms")
MACRO_CONFIG_INT(EroInputJump, ero_input_jump, 5, 0, 25, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Custom jump debounce in ms")
MACRO_CONFIG_INT(EroInputAttack, ero_input_attack, 5, 0, 25, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Custom attack debounce in ms")
MACRO_CONFIG_INT(EroInputMove, ero_input_move, 3, 0, 25, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Custom movement debounce in ms")
MACRO_CONFIG_INT(EroSmartHints, ero_smart_hints, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show Input+ tooltips")
MACRO_CONFIG_INT(EroGoresGun, ero_gores_gun, 0, 0, 2, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Gores 2.2 gun selection: 0 off, 1 double click, 2 triple click")
MACRO_CONFIG_INT(EroGoresMode, ero_gores_mode, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Toggle hammer and gun once per wheel gesture")
MACRO_CONFIG_INT(EroPerfEnabled, ero_perf_enabled, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero Performance+ Enabled")
MACRO_CONFIG_INT(EroPerfMetrics, ero_perf_metrics, 127, 0, 127, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero Performance+ Metrics")
MACRO_CONFIG_INT(EroPerfThreshold, ero_perf_threshold, 25, 1, 250, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero Performance+ Threshold")
MACRO_CONFIG_INT(EroPerfColor, ero_perf_color, 0, 0, 5, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Perf HUD Color")
MACRO_CONFIG_INT(EroPerfStyle, ero_perf_style, 1, 0, 2, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Perf HUD Style")
MACRO_CONFIG_INT(EroPerfX, ero_perf_x, 98, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero Performance+ X")
MACRO_CONFIG_INT(EroPerfY, ero_perf_y, 14, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero Performance+ Y")
MACRO_CONFIG_INT(EroPerfScale, ero_perf_scale, 100, 70, 160, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero Performance+ Scale")
MACRO_CONFIG_INT(EroPerfOpacity, ero_perf_opacity, 90, 15, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero Performance+ Opacity")
MACRO_CONFIG_INT(EroPerfSounds, ero_perf_sounds, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero Performance+ Sounds")
MACRO_CONFIG_INT(EroBgFavorites, ero_bg_favorites, 0, 0, 67108863, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Favorite gallery entries")
MACRO_CONFIG_INT(EroBgCycle, ero_bg_cycle, 0, 0, 3, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Background rotation: off, startup, 15 or 30 menu minutes")
MACRO_CONFIG_INT(EroHomeScene, ero_home_scene, 0, 0, 22, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Night, aurora, sunset, dream, minimal, installed Market background or DDNet menu map")
MACRO_CONFIG_INT(EroHomeDetail, ero_home_detail, 2, 0, 2, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Home detail: minimal, tiles, interactive tiles")
MACRO_CONFIG_INT(EroHomeWidth, ero_home_width, 380, 300, 540, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Home panel width")
MACRO_CONFIG_INT(EroHomePosition, ero_home_position, 50, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Home panel horizontal position")
MACRO_CONFIG_INT(EroPanelOpacity, ero_panel_opacity, 92, 25, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Menu panel opacity")
MACRO_CONFIG_INT(EroPanelRadius, ero_panel_radius, 10, 0, 18, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Menu corner radius")
MACRO_CONFIG_INT(TcMenuTheme, tc_menu_theme, 0, 0, 25, CFGFLAG_CLIENT | CFGFLAG_SAVE, "eroclient menu theme")
MACRO_CONFIG_STR(EroPalette7, ero_palette_7, 96, "", CFGFLAG_CLIENT | CFGFLAG_SAVE, "RGB theme and name")
MACRO_CONFIG_STR(EroPalette6, ero_palette_6, 96, "", CFGFLAG_CLIENT | CFGFLAG_SAVE, "RGB theme and name")
MACRO_CONFIG_STR(EroPalette5, ero_palette_5, 96, "", CFGFLAG_CLIENT | CFGFLAG_SAVE, "RGB theme and name")
MACRO_CONFIG_STR(EroPalette4, ero_palette_4, 96, "", CFGFLAG_CLIENT | CFGFLAG_SAVE, "RGB theme and name")
MACRO_CONFIG_STR(EroPalette3, ero_palette_3, 96, "", CFGFLAG_CLIENT | CFGFLAG_SAVE, "RGB theme and name")
MACRO_CONFIG_STR(EroPalette2, ero_palette_2, 96, "", CFGFLAG_CLIENT | CFGFLAG_SAVE, "RGB theme and name")
MACRO_CONFIG_STR(EroPalette1, ero_palette_1, 96, "", CFGFLAG_CLIENT | CFGFLAG_SAVE, "RGB theme and name")
MACRO_CONFIG_STR(EroPalette0, ero_palette_0, 96, "", CFGFLAG_CLIENT | CFGFLAG_SAVE, "RGB theme and name")
MACRO_CONFIG_INT(EroTransitions, ero_transitions, 1, 0, 3, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero Motion: Off, Standard, Expressive, Minimal")
MACRO_CONFIG_INT(EroFilter, ero_ui_filter, 0, 0, 3, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero UI Filter")
MACRO_CONFIG_INT(EroContrast, ero_ui_contrast, 0, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero UI Contrast")
MACRO_CONFIG_INT(EroQuiet, ero_ui_quiet, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero UI Quiet")
MACRO_CONFIG_INT(EroReduceFlash, ero_ui_reduce_flash, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero UI ReduceFlash")
MACRO_CONFIG_INT(EroMapFade, ero_ui_map_fade, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero UI MapFade")
MACRO_CONFIG_INT(EroMotionSpeed, ero_motion_speed, 100, 50, 200, CFGFLAG_CLIENT | CFGFLAG_SAVE, "UI motion speed in percent")
MACRO_CONFIG_INT(EroStars, ero_stars, 0, 0, 67108863, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Favorite themes")
MACRO_CONFIG_INT(TcMenuAccent, tc_menu_accent, 0, 0, 7, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Menu accent color preset")

MACRO_CONFIG_INT(TcShowChatClient, tc_show_chat_client, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show chat messages from the client such as echo")

MACRO_CONFIG_INT(TcShowFrozenText, tc_frozen_tees_text, 0, 0, 2, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show how many tees in your team are currently frozen. (0 - off, 1 - show alive, 2 - show frozen)")
MACRO_CONFIG_INT(TcShowFrozenHud, tc_frozen_tees_hud, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show frozen tee HUD")
MACRO_CONFIG_INT(TcShowFrozenHudSkins, tc_frozen_tees_hud_skins, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Use ninja skin, or darkened skin for frozen tees on hud")

MACRO_CONFIG_INT(TcFrozenHudTeeSize, tc_frozen_tees_size, 15, 8, 20, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Size of tees in frozen tee hud. (Default : 15)")
MACRO_CONFIG_INT(TcFrozenMaxRows, tc_frozen_tees_max_rows, 1, 1, 6, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Maximum number of rows in frozen tee HUD display")
MACRO_CONFIG_INT(TcFrozenHudTeamOnly, tc_frozen_tees_only_inteam, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Only render frozen tee HUD display while in team")

MACRO_CONFIG_INT(TcNameplatePingCircle, tc_nameplate_ping_circle, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Shows a circle to indicate ping in the nameplate")
MACRO_CONFIG_INT(TcNameplateCountry, tc_nameplate_country, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Shows the country flag in the nameplate")
MACRO_CONFIG_INT(TcNameplateSkins, tc_nameplate_skins, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Shows skin names in nameplates, good for finding missing skins")

MACRO_CONFIG_INT(TcFakeCtfFlags, tc_fake_ctf_flags, 0, 0, 2, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Shows fake CTF flags on people (0 = off, 1 = red, 2 = blue)")

MACRO_CONFIG_INT(TcLimitMouseToScreen, tc_limit_mouse_to_screen, 0, 0, 2, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Limit mouse to screen boundaries")
MACRO_CONFIG_INT(TcScaleMouseDistance, tc_scale_mouse_distance, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Improve mouse precision by scaling max distance to 1000")

MACRO_CONFIG_INT(TcHammerRotatesWithCursor, tc_hammer_rotates_with_cursor, 0, 0, 2, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Allow your hammer to rotate like other weapons")

MACRO_CONFIG_INT(TcMiniVoteHud, tc_mini_vote_hud, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "When enabled makes the vote UI small")

// Anti Latency Tools
MACRO_CONFIG_INT(TcRemoveAnti, tc_remove_anti, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Removes some amount of antiping & player prediction in freeze")
MACRO_CONFIG_INT(TcUnfreezeLagTicks, tc_remove_anti_ticks, 5, 0, 20, CFGFLAG_CLIENT | CFGFLAG_SAVE, "The biggest amount of prediction ticks that are removed")
MACRO_CONFIG_INT(TcUnfreezeLagDelayTicks, tc_remove_anti_delay_ticks, 25, 5, 150, CFGFLAG_CLIENT | CFGFLAG_SAVE, "How many ticks it takes to remove the maximum prediction after being frozen")

MACRO_CONFIG_INT(TcUnpredOthersInFreeze, tc_unpred_others_in_freeze, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Dont predict other players if you are frozen")
MACRO_CONFIG_INT(TcPredMarginInFreeze, tc_pred_margin_in_freeze, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Enable changing prediction margin while frozen")
MACRO_CONFIG_INT(TcPredMarginInFreezeAmount, tc_pred_margin_in_freeze_amount, 15, 0, 2000, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Set what your prediction margin while frozen should be")

MACRO_CONFIG_INT(TcShowOthersGhosts, tc_show_others_ghosts, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show ghosts for other players in their unpredicted position")
MACRO_CONFIG_INT(TcSwapGhosts, tc_swap_ghosts, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show predicted players as ghost and normal players as unpredicted")
MACRO_CONFIG_INT(TcHideFrozenGhosts, tc_hide_frozen_ghosts, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Hide Ghosts of other players if they are frozen")

MACRO_CONFIG_INT(TcPredGhostsAlpha, tc_pred_ghosts_alpha, 100, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Alpha of predicted ghosts (0-100)")
MACRO_CONFIG_INT(TcUnpredGhostsAlpha, tc_unpred_ghosts_alpha, 50, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Alpha of unpredicted ghosts (0-100)")
MACRO_CONFIG_INT(TcRenderGhostAsCircle, tc_render_ghost_as_circle, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Render Ghosts as circles instead of tee")

MACRO_CONFIG_INT(TcShowCenter, tc_show_center, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Draws lines to show the center of your screen/hitbox")
MACRO_CONFIG_INT(TcShowCenterWidth, tc_show_center_width, 0, 0, 20, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Center lines width (enabled by tc_show_center)")
MACRO_CONFIG_COL(TcShowCenterColor, tc_show_center_color, 1694498688, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Center lines color (enabled by tc_show_center)") // transparent red

MACRO_CONFIG_INT(TcFastInput, tc_fast_input, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Uses input for prediction before the next tick")
MACRO_CONFIG_INT(TcFastInputAmount, tc_fast_input_amount, 20, 1, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "How many milliseconds fast input will apply")
MACRO_CONFIG_INT(TcFastInputOthers, tc_fast_input_others, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Apply fast input to other tees")
MACRO_CONFIG_INT(TcFastInputRepredictHook, tc_fast_input_repredict_hook, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Repredict fast input hook when the direction changes (requires Sub-Tick aiming disabled)")

MACRO_CONFIG_INT(TcAntiPingImproved, tc_antiping_improved, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Different antiping smoothing algorithm, not compatible with cl_antiping_smooth")
MACRO_CONFIG_INT(TcAntiPingNegativeBuffer, tc_antiping_negative_buffer, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Helps in Gores. Allows internal certainty value to be negative which causes more conservative prediction")
MACRO_CONFIG_INT(TcAntiPingStableDirection, tc_antiping_stable_direction, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Predicts optimistically along the tees stable axis to reduce delay in gaining overall stability")
MACRO_CONFIG_INT(TcAntiPingUncertaintyScale, tc_antiping_uncertainty_scale, 150, 25, 400, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Determines uncertainty duration as a factor of ping, 100 = 1.0")

MACRO_CONFIG_INT(TcColorFreeze, tc_color_freeze, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Use skin colors for frozen tees")
MACRO_CONFIG_INT(TcColorFreezeDarken, tc_color_freeze_darken, 90, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Makes color of tees darker when in freeze (0-100)")
MACRO_CONFIG_INT(TcColorFreezeFeet, tc_color_freeze_feet, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Also use color for frozen tee feet")

// Revert Variables
MACRO_CONFIG_INT(TcSmoothPredictionMargin, tc_prediction_margin_smooth, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Makes prediction margin transition smooth, causes worse ping jitter adjustment (reverts a DDNet change)")
MACRO_CONFIG_INT(TcFrozenKatana, tc_frozen_katana, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show katana on frozen players (reverts a DDNet change)")
MACRO_CONFIG_INT(TcOldTeamColors, tc_old_team_colors, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Use rainbow team colors (reverts a DDNet change)")
MACRO_CONFIG_INT(TcRevertHookLine, tc_revert_hook_line, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Revert hookline tip behavior")

// Outline Variables
MACRO_CONFIG_INT(TcOutline, tc_outline, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Draws outlines")
MACRO_CONFIG_INT(TcOutlineEntities, tc_outline_in_entities, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Only show outlines in entities")

MACRO_CONFIG_INT(TcOutlineSolid, tc_outline_solid, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Draws outline around hook and unhook")
MACRO_CONFIG_INT(TcOutlineFreeze, tc_outline_freeze, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Draws outline around freeze and deep")
MACRO_CONFIG_INT(TcOutlineUnfreeze, tc_outline_unfreeze, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Draws outline around unfreeze and undeep")
MACRO_CONFIG_INT(TcOutlineKill, tc_outline_kill, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Draws outline around kill")
MACRO_CONFIG_INT(TcOutlineTele, tc_outline_tele, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Draws outline around teleporters")

MACRO_CONFIG_INT(TcOutlineWidthSolid, tc_outline_width_solid, 2, 1, 16, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Width of outline around hook and unhook")
MACRO_CONFIG_INT(TcOutlineWidthFreeze, tc_outline_width_freeze, 2, 1, 16, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Width of outline around freeze and deep")
MACRO_CONFIG_INT(TcOutlineWidthUnfreeze, tc_outline_width_unfreeze, 2, 1, 16, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Width of outline around unfreeze and undeep")
MACRO_CONFIG_INT(TcOutlineWidthKill, tc_outline_width_kill, 2, 1, 16, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Width of outline around kill")
MACRO_CONFIG_INT(TcOutlineWidthTele, tc_outline_width_tele, 2, 1, 16, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Width of outline around teleporters")

MACRO_CONFIG_COL(TcOutlineColorSolid, tc_outline_color_solid, 4294901760, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Color of outline around hook and unhook") // 255 0 0 0
MACRO_CONFIG_COL(TcOutlineColorFreeze, tc_outline_color_freeze, 4294901760, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Color of outline around freeze and deep") // 255 0 0 0
MACRO_CONFIG_COL(TcOutlineColorUnfreeze, tc_outline_color_unfreeze, 4294901760, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Color of outline around unfreeze and undeep") // 255 0 0 0
MACRO_CONFIG_COL(TcOutlineColorKill, tc_outline_color_kill, 4294901760, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Color of outline around kill") // 0 0 0
MACRO_CONFIG_COL(TcOutlineColorTele, tc_outline_color_tele, 4294901760, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Color of outline around teleporters") // 255 0 0 0

// Indicator Variables
MACRO_CONFIG_COL(TcIndicatorAlive, tc_indicator_alive, 255, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Color of alive tees in player indicator")
MACRO_CONFIG_COL(TcIndicatorFreeze, tc_indicator_freeze, 65407, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Color of frozen tees in player indicator")
MACRO_CONFIG_COL(TcIndicatorSaved, tc_indicator_dead, 0, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Color of tees who is getting saved in player indicator")
MACRO_CONFIG_INT(TcIndicatorOffset, tc_indicator_offset, 42, 16, 200, CFGFLAG_CLIENT | CFGFLAG_SAVE, "(16-128) Offset of indicator position")
MACRO_CONFIG_INT(TcIndicatorOffsetMax, tc_indicator_offset_max, 100, 16, 200, CFGFLAG_CLIENT | CFGFLAG_SAVE, "(16-128) Max indicator offset for variable offset setting")
MACRO_CONFIG_INT(TcIndicatorVariableDistance, tc_indicator_variable_distance, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Indicator circles will be further away the further the tee is")
MACRO_CONFIG_INT(TcIndicatorMaxDistance, tc_indicator_variable_max_distance, 1000, 500, 7000, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Maximum tee distance for variable offset")
MACRO_CONFIG_INT(TcIndicatorRadius, tc_indicator_radius, 4, 1, 16, CFGFLAG_CLIENT | CFGFLAG_SAVE, "(1-16) indicator circle size")
MACRO_CONFIG_INT(TcIndicatorOpacity, tc_indicator_opacity, 50, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Opacity of indicator circles")
MACRO_CONFIG_INT(TcPlayerIndicator, tc_player_indicator, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show radial indicator of other tees")
MACRO_CONFIG_INT(TcPlayerIndicatorFreeze, tc_player_indicator_freeze, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Only show frozen tees in indicator")
MACRO_CONFIG_INT(TcIndicatorTeamOnly, tc_indicator_inteam, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Only show indicator while in team")
MACRO_CONFIG_INT(TcIndicatorTees, tc_indicator_tees, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show tees instead of circles")
MACRO_CONFIG_INT(TcIndicatorHideVisible, tc_indicator_hide_visible_tees, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Don't show tees that are on your screen")

// Bind Wheel
MACRO_CONFIG_INT(TcResetBindWheelMouse, tc_reset_bindwheel_mouse, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Reset position of mouse when opening bindwheel")

// Regex chat matching
MACRO_CONFIG_STR(TcRegexChatIgnore, tc_regex_chat_ignore, 512, "", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Filters out chat messages based on a regular expression.")

// Misc visual
MACRO_CONFIG_INT(TcWhiteFeet, tc_white_feet, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Render all feet as perfectly white base color")
MACRO_CONFIG_STR(TcWhiteFeetSkin, tc_white_feet_skin, 255, "x_ninja", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Base skin for white feet")
MACRO_CONFIG_INT(TcRenderWeaponsAsGun, tc_render_weapons_as_gun, 0, 0, 2, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Renders weapons as the gun sprite instead of the weapon, with the exception of hammer and ninja (1 = with hue, 2 = without hue)")
MACRO_CONFIG_INT(TcMovingTilesEntities, tc_moving_tiles_entities, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show moving tiles in entities")

MACRO_CONFIG_INT(TcMiniDebug, tc_mini_debug, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show position and angle")

MACRO_CONFIG_INT(TcNotifyWhenLast, tc_last_notify, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Notify when you are last")
MACRO_CONFIG_STR(TcNotifyWhenLastText, tc_last_notify_text, 64, "Last!", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Text for last notify")
MACRO_CONFIG_COL(TcNotifyWhenLastColor, tc_last_notify_color, 256, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Color for last notify")
MACRO_CONFIG_INT(TcNotifyWhenLastX, tc_last_notify_x, 20, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Horizontal position for last notify as percentage of screen width")
MACRO_CONFIG_INT(TcNotifyWhenLastY, tc_last_notify_y, 1, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Vertical position for last notify as percentage of screen height")
MACRO_CONFIG_INT(TcNotifyWhenLastSize, tc_last_notify_size, 10, 0, 50, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Font size for last notify")

MACRO_CONFIG_INT(TcRenderCursorSpec, tc_cursor_in_spec, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Render your gun cursor when spectating in freeview")
MACRO_CONFIG_INT(TcRenderCursorSpecAlpha, tc_cursor_in_spec_alpha, 100, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Alpha of cursor in freeview")

// MACRO_CONFIG_INT(TcRenderNameplateSpec, tc_render_nameplate_spec, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Render nameplates when spectating")

MACRO_CONFIG_INT(TcTinyTees, tc_tiny_tees, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Render tees smaller")
MACRO_CONFIG_INT(TcTinyTeeSize, tc_indicator_tees_size, 100, 85, 115, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Define the Size of the Tiny Tee")
MACRO_CONFIG_INT(TcTinyTeesOthers, tc_tiny_tees_others, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Render other tees smaller")

MACRO_CONFIG_INT(TcCursorScale, tc_cursor_scale, 100, 0, 500, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Percentage to scale the in game cursor by as a percentage (50 = half, 200 = double)")

// Profiles
MACRO_CONFIG_INT(TcProfileSkin, tc_profile_skin, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Apply skin in profiles")
MACRO_CONFIG_INT(TcProfileName, tc_profile_name, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Apply name in profiles")
MACRO_CONFIG_INT(TcProfileClan, tc_profile_clan, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Apply clan in profiles")
MACRO_CONFIG_INT(TcProfileFlag, tc_profile_flag, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Apply flag in profiles")
MACRO_CONFIG_INT(TcProfileColors, tc_profile_colors, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Apply colors in profiles")
MACRO_CONFIG_INT(TcProfileEmote, tc_profile_emote, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Apply emote in profiles")
MACRO_CONFIG_INT(TcProfileOverwriteClanWithEmpty, tc_profile_overwrite_clan_with_empty, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Overwrite clan name even if profile has an empty clan name")

// Rainbow
MACRO_CONFIG_INT(TcRainbowTees, tc_rainbow_tees, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Turn on rainbow client side")
MACRO_CONFIG_INT(TcRainbowHook, tc_rainbow_hook, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Rainbow hook")
MACRO_CONFIG_INT(TcRainbowWeapon, tc_rainbow_weapon, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Rainbow Weapons")

MACRO_CONFIG_INT(TcRainbowOthers, tc_rainbow_others, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Turn on rainbow client side for others")
MACRO_CONFIG_INT(TcRainbowMode, tc_rainbow_mode, 1, 1, 4, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Rainbow mode (1: rainbow, 2: pulse, 3: darkness, 4: random)")
MACRO_CONFIG_INT(TcRainbowSpeed, tc_rainbow_speed, 100, 0, 10000, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Rainbow speed as a percentage (50 = half speed, 200 = double speed)")

// War List
MACRO_CONFIG_INT(TcWarList, tc_warlist, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Toggles war list visuals")
MACRO_CONFIG_INT(TcWarListShowClan, tc_warlist_show_clan_if_war, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show clan in nameplate if there is a war")
MACRO_CONFIG_INT(TcWarListReason, tc_warlist_reason, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show war reason")
MACRO_CONFIG_INT(TcWarListChat, tc_warlist_chat, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show war colors in chat")
MACRO_CONFIG_INT(TcWarListScoreboard, tc_warlist_scoreboard, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show war colors in scoreboard")
MACRO_CONFIG_INT(TcWarListAllowDuplicates, tc_warlist_allow_duplicates, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Allow duplicate war entries")
MACRO_CONFIG_INT(TcWarListSpectate, tc_warlist_spectate, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show war colors in spectator menu")

MACRO_CONFIG_INT(TcWarListIndicator, tc_warlist_indicator, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Use warlist for indicator")
MACRO_CONFIG_INT(TcWarListIndicatorColors, tc_warlist_indicator_colors, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show warlist colors instead of freeze colors")
MACRO_CONFIG_INT(TcWarListIndicatorAll, tc_warlist_indicator_all, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show all groups")
MACRO_CONFIG_INT(TcWarListIndicatorEnemy, tc_warlist_indicator_enemy, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show players from the first group")
MACRO_CONFIG_INT(TcWarListIndicatorTeam, tc_warlist_indicator_team, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show players from second group")

// Status Bar
MACRO_CONFIG_INT(TcStatusBar, tc_statusbar, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Enable status bar")

MACRO_CONFIG_INT(TcStatusBar12HourClock, tc_statusbar_12_hour_clock, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Use 12 hour clock in local time")
MACRO_CONFIG_INT(TcStatusBarLocalTimeSeconds, tc_statusbar_local_time_seconds, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show seconds in local time")
MACRO_CONFIG_INT(TcStatusBarHeight, tc_statusbar_height, 8, 1, 16, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Height of the status bar")

MACRO_CONFIG_COL(TcStatusBarColor, tc_statusbar_color, 3221225472, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Status bar background color")
MACRO_CONFIG_COL(TcStatusBarTextColor, tc_statusbar_text_color, 4278190335, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Status bar text color")
MACRO_CONFIG_INT(TcStatusBarAlpha, tc_statusbar_alpha, 75, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Status bar background alpha")
MACRO_CONFIG_INT(TcStatusBarTextAlpha, tc_statusbar_text_alpha, 100, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Status bar text alpha")

MACRO_CONFIG_INT(TcStatusBarLabels, tc_statusbar_labels, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show labels on status bar entries")
MACRO_CONFIG_STR(TcStatusBarScheme, tc_statusbar_scheme, 128, "ac pf r", CFGFLAG_CLIENT | CFGFLAG_SAVE, "The order in which to show status bar items")

// Trails
MACRO_CONFIG_INT(TcTeeTrail, tc_tee_trail, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Enable Tee trails")
MACRO_CONFIG_INT(TcTeeTrailOthers, tc_tee_trail_others, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show tee trails for other players")
MACRO_CONFIG_INT(TcTeeTrailWidth, tc_tee_trail_width, 15, 0, 20, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Tee trail width")
MACRO_CONFIG_INT(TcTeeTrailLength, tc_tee_trail_length, 25, 5, 200, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Tee trail length")
MACRO_CONFIG_INT(TcTeeTrailAlpha, tc_tee_trail_alpha, 80, 1, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Tee trail alpha")
MACRO_CONFIG_COL(TcTeeTrailColor, tc_tee_trail_color, 255, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Tee trail color")
MACRO_CONFIG_INT(TcTeeTrailTaper, tc_tee_trail_taper, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Taper tee trail over length")
MACRO_CONFIG_INT(TcTeeTrailFade, tc_tee_trail_fade, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Fade trail alpha over length")
MACRO_CONFIG_INT(TcTeeTrailColorMode, tc_tee_trail_color_mode, 1, 1, 5, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Tee trail color mode (1: Solid color, 2: Current Tee color, 3: Rainbow, 4: Color based on Tee speed, 5: Random)")

// Chat Reply
MACRO_CONFIG_INT(TcAutoReplyMuted, tc_auto_reply_muted, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Auto reply to muted players with a message")
MACRO_CONFIG_STR(TcAutoReplyMutedMessage, tc_auto_reply_muted_message, 128, "I have muted you", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Message to reply to muted players")
MACRO_CONFIG_INT(TcAutoReplyMinimized, tc_auto_reply_minimized, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Auto reply when your game is minimized")
MACRO_CONFIG_STR(TcAutoReplyMinimizedMessage, tc_auto_reply_minimized_message, 128, "I am not tabbed in", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Message to reply when your game is minimized")

// Voting
MACRO_CONFIG_INT(TcAutoVoteWhenFar, tc_auto_vote_when_far, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Auto vote no if you far on a map")
MACRO_CONFIG_STR(TcAutoVoteWhenFarMessage, tc_auto_vote_when_far_message, 128, "", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Message to send when auto far vote happens, leave empty to disable")
MACRO_CONFIG_INT(TcAutoVoteWhenFarTime, tc_auto_vote_when_far_time, 5, 0, 20, CFGFLAG_CLIENT | CFGFLAG_SAVE, "How long until auto vote far happens")

// Font
MACRO_CONFIG_STR(TcCustomFont, tc_custom_font, 255, "DejaVu Sans", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Custom font face")

// Bg Draw
MACRO_CONFIG_INT(TcBgDrawWidth, tc_bg_draw_width, 5, 1, 50, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Width of background draw strokes")
MACRO_CONFIG_INT(TcBgDrawFadeTime, tc_bg_draw_fade_time, 0, 0, 600, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Time until strokes disappear (0 = never)")
MACRO_CONFIG_INT(TcBgDrawMaxItems, tc_bg_draw_max_items, 128, 0, 2048, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Maximum number of strokes")
MACRO_CONFIG_COL(TcBgDrawColor, tc_bg_draw_color, 14024576, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Color of background draw strokes")
MACRO_CONFIG_INT(TcBgDrawAutoSaveLoad, tc_bg_draw_auto_save_load, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Automatically save and load background drawings")

// Translate
MACRO_CONFIG_STR(TcTranslateBackend, tc_translate_backend, 32, "libretranslate", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Legacy provider preference. Chat translation uses LibreTranslate only")
MACRO_CONFIG_STR(TcTranslateTarget, tc_translate_target, 16, "en", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Translate target language (must be 2 character ISO 639 code)")
MACRO_CONFIG_STR(TcTranslateEndpoint, tc_translate_endpoint, 256, "", CFGFLAG_CLIENT | CFGFLAG_SAVE, "LibreTranslate HTTPS /translate endpoint or HTTP loopback")
MACRO_CONFIG_STR(TcTranslateKey, tc_translate_key, 256, "", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Legacy key, unused by Ero Chat+")
MACRO_CONFIG_INT(TcTranslateAuto, tc_translate_auto, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Automatically translate incoming messages")
MACRO_CONFIG_INT(TcTranslateOutgoing, tc_translate_outgoing, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Translate your own outgoing chat messages into another language before sending them")
MACRO_CONFIG_STR(TcTranslateOutgoingTarget, tc_translate_outgoing_target, 16, "en", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Language to translate your outgoing messages into (must be 2 character ISO 639 code)")

// Animations
MACRO_CONFIG_INT(TcAnimateWheelTime, tc_animate_wheel_time, 80, 0, 1000, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Duration of emote and bind wheel animations, in milliseconds (0 == no animation, 1000 = 1 second)")

// Pets
MACRO_CONFIG_INT(TcPetShow, tc_pet_show, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show a pet")
MACRO_CONFIG_STR(TcPetSkin, tc_pet_skin, 24, "twinbop", CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_INSENSITIVE, "Pet skin")
MACRO_CONFIG_INT(TcPetSize, tc_pet_size, 60, 10, 500, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Size of the pet as a percentage of a normal player")
MACRO_CONFIG_INT(TcPetAlpha, tc_pet_alpha, 90, 10, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Alpha of pet (100 = fully opaque, 50 = half transparent)")

// Change name near finish
MACRO_CONFIG_INT(TcChangeNameNearFinish, tc_change_name_near_finish, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Attempt to change your name when near finish")
MACRO_CONFIG_STR(TcFinishName, tc_finish_name, 16, "nameless tee", CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_INSENSITIVE, "Name to change to when near finish when tc_change_name_near_finish is 1")

// Flags
MACRO_CONFIG_INT(TcTClientSettingsTabs, tc_tclient_settings_tabs, 0, 0, 65536, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Bit flags to disable settings tabs")

// Volleyball
MACRO_CONFIG_INT(TcVolleyBallBetterBall, tc_volleyball_better_ball, 1, 0, 2, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Make frozen players in volleyball look more like volleyballs (0 = disabled, 1 = in volleyball maps, 2 = always)")
MACRO_CONFIG_STR(TcVolleyBallBetterBallSkin, tc_volleyball_better_ball_skin, 24, "Volleyball", CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_INSENSITIVE, "Player skin to use for better volleyball ball")

// Mod
MACRO_CONFIG_INT(TcShowPlayerHitBoxes, tc_show_player_hit_boxes, 0, 0, 2, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show player hit boxes (1 = predicted, 2 = predicted and unpredicted)")
MACRO_CONFIG_INT(TcHideChatBubbles, tc_hide_chat_bubbles, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Hide your own chat bubbles, only works when authed in remote console")
MACRO_CONFIG_INT(TcModWeapon, tc_mod_weapon, 0, 0, 1, CFGFLAG_CLIENT, "Run a command (default kill) when you point and shoot at someone, only works when authed in remote console")
MACRO_CONFIG_STR(TcModWeaponCommand, tc_mod_weapon_command, 256, "rcon kill_pl", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Command to run with tc_mod_weapon, id is appended to end of command")

// Run on join
MACRO_CONFIG_STR(TcExecuteOnConnect, tc_execute_on_connect, 100, "", CFGFLAG_CLIENT | CFGFLAG_SAVE, "")
MACRO_CONFIG_STR(TcExecuteOnJoin, tc_execute_on_join, 100, "", CFGFLAG_CLIENT | CFGFLAG_SAVE, "")
MACRO_CONFIG_INT(TcExecuteOnJoinDelay, tc_execute_on_join_delay, 7, 7, 50000, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Tick delay before executing tc_execute_on_join")

// Custom Communities
MACRO_CONFIG_STR(TcCustomCommunitiesUrl, tc_custom_communities_url, 256, "https://raw.githubusercontent.com/TaterClient/ddnet-custom-communities/refs/heads/main/custom-communities-ddnet-info.json", CFGFLAG_CLIENT | CFGFLAG_SAVE, "URL to fetch custom communities from (must be https), empty to disable")

// Discord RPC
MACRO_CONFIG_INT(TcDiscordRPC, tc_discord_rpc, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Toggle discord RPC (requires restart)") // broken

MACRO_CONFIG_INT(TcShowLocalTimeSeconds, tc_show_local_time_seconds, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show local time in seconds")

// Configs tab UI
MACRO_CONFIG_INT(TcUiShowDDNet, tc_ui_show_ddnet, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show DDNet domain in Configs tab")
MACRO_CONFIG_INT(TcUiShowTClient, tc_ui_show_tclient, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show TClient domain in Configs tab")
MACRO_CONFIG_INT(TcUiOnlyModified, tc_ui_only_modified, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show only modified settings in Configs tab")
MACRO_CONFIG_INT(TcUiCompactList, tc_ui_compact_list, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Use compact row layout in Configs tab")

// Dummy Info
MACRO_CONFIG_INT(TcShowhudDummyPosition, tc_showhud_dummy_position, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show ingame HUD (Dummy Position)")
MACRO_CONFIG_INT(TcShowhudDummySpeed, tc_showhud_dummy_speed, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show ingame HUD (Dummy Speed)")
MACRO_CONFIG_INT(TcShowhudDummyAngle, tc_showhud_dummy_angle, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show ingame HUD (Dummy Aim Angle)")
MACRO_CONFIG_INT(EroVelocity, ero_velocity, 0, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Camera velocity offset in world units")
MACRO_CONFIG_INT(EroStabilizer, ero_stabilizer, 0, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Smooth small visual camera movements")
MACRO_CONFIG_INT(EroFreeze, ero_freeze, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Suppress velocity offset while frozen")
MACRO_CONFIG_INT(EroRecenter, ero_recenter, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Recenter on teleport and respawn")
MACRO_CONFIG_INT(EroCursor, ero_cursor, 0, 0, 2, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cursor style: native, ring or diamond")
MACRO_CONFIG_COL(EroCursorColor, ero_cursor_color, 4278190335, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cursor tint")
MACRO_CONFIG_INT(EroSpecKey, ero_spec_key, 293, -1, 16383, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Better Spectator shortcut, key plus modifier mask times 512")
MACRO_CONFIG_STR(EroHomeButtons, ero_home_buttons_v1, 256, "", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Normalized home button positions and scales")
MACRO_CONFIG_INT(EroSpectatorPlus, ero_spectator_plus, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero SpectatorPlus")
MACRO_CONFIG_INT(EroMentionColor, ero_mention_color, 0, 0, 5, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero MentionColor")
MACRO_CONFIG_INT(EroMentionSize, ero_mention_size, 26, 14, 48, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero MentionSize")
MACRO_CONFIG_INT(EroMentionSeconds, ero_mention_seconds, 3, 1, 10, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero MentionSeconds")
MACRO_CONFIG_INT(EroWidgetProgressEnabled, ero_widget_progress_enabled, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetProgressEnabled")
MACRO_CONFIG_INT(EroWidgetProgressX, ero_widget_progress_x, 50, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetProgressX")
MACRO_CONFIG_INT(EroWidgetProgressY, ero_widget_progress_y, 17, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetProgressY")
MACRO_CONFIG_INT(EroWidgetProgressScale, ero_widget_progress_scale, 100, 50, 200, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetProgressScale")
MACRO_CONFIG_INT(EroWidgetProgressOpacity, ero_widget_progress_opacity, 100, 10, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetProgressOpacity")
MACRO_CONFIG_INT(EroWidgetProgressColor, ero_widget_progress_color, 0, 0, 5, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetProgressColor")
MACRO_CONFIG_INT(EroWidgetProgressStyle, ero_widget_progress_style, 1, 0, 2, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetProgressStyle")
MACRO_CONFIG_INT(EroWidgetSpeedEnabled, ero_widget_speed_enabled, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetSpeedEnabled")
MACRO_CONFIG_INT(EroWidgetSpeedX, ero_widget_speed_x, 97, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetSpeedX")
MACRO_CONFIG_INT(EroWidgetSpeedY, ero_widget_speed_y, 33, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetSpeedY")
MACRO_CONFIG_INT(EroWidgetSpeedScale, ero_widget_speed_scale, 100, 50, 200, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetSpeedScale")
MACRO_CONFIG_INT(EroWidgetSpeedOpacity, ero_widget_speed_opacity, 100, 10, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetSpeedOpacity")
MACRO_CONFIG_INT(EroWidgetSpeedColor, ero_widget_speed_color, 0, 0, 5, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetSpeedColor")
MACRO_CONFIG_INT(EroWidgetSpeedStyle, ero_widget_speed_style, 1, 0, 2, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetSpeedStyle")
MACRO_CONFIG_INT(EroWidgetAngleEnabled, ero_widget_angle_enabled, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetAngleEnabled")
MACRO_CONFIG_INT(EroWidgetAngleX, ero_widget_angle_x, 97, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetAngleX")
MACRO_CONFIG_INT(EroWidgetAngleY, ero_widget_angle_y, 40, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetAngleY")
MACRO_CONFIG_INT(EroWidgetAngleScale, ero_widget_angle_scale, 100, 50, 200, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetAngleScale")
MACRO_CONFIG_INT(EroWidgetAngleOpacity, ero_widget_angle_opacity, 100, 10, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetAngleOpacity")
MACRO_CONFIG_INT(EroWidgetAngleColor, ero_widget_angle_color, 0, 0, 5, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetAngleColor")
MACRO_CONFIG_INT(EroWidgetAngleStyle, ero_widget_angle_style, 1, 0, 2, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetAngleStyle")
MACRO_CONFIG_INT(EroWidgetDummyEnabled, ero_widget_dummy_enabled, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetDummyEnabled")
MACRO_CONFIG_INT(EroWidgetDummyX, ero_widget_dummy_x, 97, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetDummyX")
MACRO_CONFIG_INT(EroWidgetDummyY, ero_widget_dummy_y, 47, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetDummyY")
MACRO_CONFIG_INT(EroWidgetDummyScale, ero_widget_dummy_scale, 100, 50, 200, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetDummyScale")
MACRO_CONFIG_INT(EroWidgetDummyOpacity, ero_widget_dummy_opacity, 100, 10, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetDummyOpacity")
MACRO_CONFIG_INT(EroWidgetDummyColor, ero_widget_dummy_color, 0, 0, 5, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetDummyColor")
MACRO_CONFIG_INT(EroWidgetDummyStyle, ero_widget_dummy_style, 1, 0, 2, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetDummyStyle")
MACRO_CONFIG_INT(EroWidgetLocalEnabled, ero_widget_local_enabled, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetLocalEnabled")
MACRO_CONFIG_INT(EroWidgetLocalX, ero_widget_local_x, 97, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetLocalX")
MACRO_CONFIG_INT(EroWidgetLocalY, ero_widget_local_y, 54, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetLocalY")
MACRO_CONFIG_INT(EroWidgetLocalScale, ero_widget_local_scale, 100, 50, 200, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetLocalScale")
MACRO_CONFIG_INT(EroWidgetLocalOpacity, ero_widget_local_opacity, 100, 10, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetLocalOpacity")
MACRO_CONFIG_INT(EroWidgetLocalColor, ero_widget_local_color, 0, 0, 5, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetLocalColor")
MACRO_CONFIG_INT(EroWidgetLocalStyle, ero_widget_local_style, 1, 0, 2, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetLocalStyle")
MACRO_CONFIG_INT(EroChatPanel, ero_chat_panel, 55, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero Chat panel")
MACRO_CONFIG_INT(EroChatRadius, ero_chat_radius, 6, 0, 24, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero Chat radius")
MACRO_CONFIG_INT(EroChatInput, ero_chat_input, 91, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero Chat input")
MACRO_CONFIG_INT(EroChatGap, ero_chat_gap, 0, 0, 20, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero Chat gap")
MACRO_CONFIG_INT(EroChatNick, ero_chat_nick, 0, 0, 5, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero Chat nick")
MACRO_CONFIG_INT(EroChatBody, ero_chat_body, 0, 0, 5, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero Chat body")
MACRO_CONFIG_INT(EroChatMention, ero_chat_mention, 0, 0, 5, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero Chat mention")
MACRO_CONFIG_INT(EroChatOutline, ero_chat_outline, 1, 0, 3, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero Chat outline")
MACRO_CONFIG_INT(EroChatStroke, ero_chat_stroke, 0, 0, 5, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero Chat stroke")
MACRO_CONFIG_INT(EroChatLimit, ero_chat_limit, 64, 1, 64, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero Chat limit")
MACRO_CONFIG_INT(EroChatHold, ero_chat_hold, 14, 1, 60, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero Chat hold")
MACRO_CONFIG_INT(EroChatFade, ero_chat_fade, 20, 1, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero Chat fade (tenths of a second)")
MACRO_CONFIG_INT(EroWidgetChatOpacity, ero_widget_chat_opacity, 100, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetChatOpacity")
MACRO_CONFIG_INT(EroWidgetChatColor, ero_widget_chat_color, 0, 0, 5, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetChatColor")
MACRO_CONFIG_INT(EroWidgetChatStyle, ero_widget_chat_style, 1, 0, 2, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetChatStyle")
MACRO_CONFIG_INT(EroWidgetDummySpeedEnabled, ero_widget_dummy_speed_enabled, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetDummySpeedEnabled")
MACRO_CONFIG_INT(EroWidgetDummySpeedX, ero_widget_dummy_speed_x, 97, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetDummySpeedX")
MACRO_CONFIG_INT(EroWidgetDummySpeedY, ero_widget_dummy_speed_y, 61, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetDummySpeedY")
MACRO_CONFIG_INT(EroWidgetDummySpeedScale, ero_widget_dummy_speed_scale, 100, 50, 200, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetDummySpeedScale")
MACRO_CONFIG_INT(EroWidgetDummySpeedOpacity, ero_widget_dummy_speed_opacity, 100, 10, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetDummySpeedOpacity")
MACRO_CONFIG_INT(EroWidgetDummySpeedColor, ero_widget_dummy_speed_color, 0, 0, 5, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetDummySpeedColor")
MACRO_CONFIG_INT(EroWidgetDummySpeedStyle, ero_widget_dummy_speed_style, 1, 0, 2, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetDummySpeedStyle")
MACRO_CONFIG_INT(EroWidgetDummyAngleEnabled, ero_widget_dummy_angle_enabled, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetDummyAngleEnabled")
MACRO_CONFIG_INT(EroWidgetDummyAngleX, ero_widget_dummy_angle_x, 97, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetDummyAngleX")
MACRO_CONFIG_INT(EroWidgetDummyAngleY, ero_widget_dummy_angle_y, 68, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetDummyAngleY")
MACRO_CONFIG_INT(EroWidgetDummyAngleScale, ero_widget_dummy_angle_scale, 100, 50, 200, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetDummyAngleScale")
MACRO_CONFIG_INT(EroWidgetDummyAngleOpacity, ero_widget_dummy_angle_opacity, 100, 10, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetDummyAngleOpacity")
MACRO_CONFIG_INT(EroWidgetDummyAngleColor, ero_widget_dummy_angle_color, 0, 0, 5, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetDummyAngleColor")
MACRO_CONFIG_INT(EroWidgetDummyAngleStyle, ero_widget_dummy_angle_style, 1, 0, 2, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ero WidgetDummyAngleStyle")
MACRO_CONFIG_INT(EroHudLocks, ero_hud_locks, 0, 0, 65535, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Locked HUD positions")
