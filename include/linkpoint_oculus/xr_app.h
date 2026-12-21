// xr_app.h — M12 the app that owns the wiring.
//
// The M12.1 logic half: the VrApp object. main.cpp builds the
// subsystems ad hoc and never joins them — the bridge, the login
// controller, the resumer, the frame loop, the rig, the panels,
// the panel manager, the mirror status — and M7 / M11 wired
// pairs of pieces together, but nothing owned the session
// lifecycle or the per-frame heartbeat. VrApp is that owner:
//   * start_session(now) / stop_session(now) — the in-world
//     session lifecycle, in one place, in the M7.4 teardown
//     order: close the open panel, stop the play-time
//     session (which writes the finished session back to
//     the store), stop the resumer (which zeroes the stored
//     password), request the M1 diagnostics flush (M12.6 —
//     the queued reports go out at logout instead of
//     waiting for the next launch; the request runs the
//     hook on the background thread mirror_window already
//     uses at launch, never on the teardown path itself).
//     A successful stop also clears the cached status
//     block (M12.7), so the mirror window never shows a
//     stale in-session block after logout — the M10.6
//     session summary is the post-logout block instead.
//     Starting notes activity on the idle tracker, so a
//     fresh session starts active. A successful start
//     also resyncs the wired M12.4 chat-toast notifier
//     (M14.1), so the toast stream starts fresh at the
//     log's current end — history the log already holds
//     never toasts as if it just arrived, and a
//     missed-messages latch from the last session is
//     cleared instead of surviving into the new one.
//   * tick(now, had_input) — the per-frame heartbeat the
//     frame loop calls: input notes activity on the idle
//     tracker (a quiet frame advances it instead), the
//     resumer's retry schedule advances, and the idle
//     tracker's away / returned transitions are forwarded
//     as the app's own events, so the frame loop reads one
//     list to learn what this frame did. A successful tick
//     also refreshes the cached status block (M12.7), so
//     the mirror window reads the block assembled on the
//     latest frame instead of re-reading live mid-frame.
//     A tick also polls the wired M12.4 chat-toast
//     notifier (M13.5 — one drain of the chat log into
//     the toast queue per frame, so a new message toasts
//     without the frame loop driving the notifier by
//     hand), and forwards the toasts it posted as the
//     app's own kToastPosted events; the notifier's
//     missed_messages() latch is visible through
//     missed_chat_messages(), so the mirror window can
//     print it instead of it sitting unread on a
//     subsystem the app never asks. A poll refusal never
//     fails a frame (the resumer's tick refusal is
//     ignored the same way) — the notifier keeps its
//     place at the refused message and retries it on the
//     next frame. M17.2: while the wired chat panel is
//     visible the drain is suppressed instead — the
//     wearer is already reading the chat, so the tick
//     marks the new lines seen (the notifier's resync(),
//     seen without a toast) instead of posting them, and
//     the missed latch never fires for a suppressed line;
//     a toast already posted stays until its M16.4 expiry.
//     A tick also notes the newly-seen log lines into the
//     wired session summary (M17.3 — the M13.1 chat watch):
//     one note per line the drain just saw, sent when
//     from_self, received otherwise, so the caller stops
//     calling note_message() by hand. The watch rides the
//     log's messages() with a stamp watermark of its own
//     — the posted_s of the last line noted, plus the
//     lines at that stamp already noted — the same shape
//     as the notifier's own watermark, because a count
//     would break on the resync branch: resync() resets
//     the notifier's seen_count() to the log's current
//     size, so a tail of length seen_count() minus the
//     baseline reads zero on every suppressed tick once
//     the log has ever dropped a line, and the summary
//     would stop counting entirely while the chat panel
//     is open. The watch runs after the poll branch and
//     before the log prune, so a line pruned on this
//     frame was already noted, and it runs on a
//     suppressed tick too — suppression stops the toast,
//     not the count, because the wearer still read the
//     line in the panel. A line dropped from the log
//     before any tick saw it is never counted (the log
//     keeps no lifetime total, so its from_self is
//     unrecoverable) — the missed-messages latch is the
//     record of that loss, and a line dropped after
//     being seen was already counted. The watch emits
//     no app event, the way note_message() emits none,
//     and it needs both a summary and a notifier wired:
//     with a summary but no notifier the caller keeps
//     noting by hand. A refused note never fails a
//     frame — the watch stops at the refused line and
//     the next tick retries it, the way a refused poll
//     keeps its place.
//     A tick also polls the wired M12.5 onboarding gate
//     (M14.2 — one update() per tick that passes
//     validation, before the session check, so the gate
//     opens the moment the flow hides instead of waiting
//     for the Win32 leg to ask after every flow click);
//     a refused update never fails a frame, the way a
//     refused notifier poll never does, and the gate's
//     own events carry the open transition. The poll is
//     the one exception to a refused tick leaving the
//     subsystems untouched: a tick with no session running
//     still polls the gate, because the frame loop ticks
//     from launch, before any session exists, and that is
//     how the gate opens during onboarding.
//     A tick also advances the wired M9.4 gesture player
//     (M14.6 — one tick() per successful tick, after the
//     session check, so a one-shot gesture finishes on a
//     frame and the finish is forwarded as the app's own
//     kGestureFinished event); a refused player tick never
//     fails a frame, the way a refused notifier poll never
//     does — the player keeps its place and the finish
//     surfaces when the app clock catches up. A tick also
//     notes the gesture starts into the wired session
//     summary (M17.4 — the M13.1 gesture watch): the app's
//     own play_gesture() notes the play at call time, and
//     the tick notes the starts a picker-panel click drove
//     directly, reading the player's leftover events before
//     the tick below clears them — a panel-driven start
//     never reaches the app's forwarded events, so the
//     queue text's "from the player events it already
//     forwards" would miss every panel-driven play, and a
//     pure tick-only watch would lose a play replaced by
//     another play before any tick saw it. A start already
//     noted is skipped by the remembered (kind, at_s); a
//     stop or finish for the remembered gesture clears it,
//     so a restart of the same kind at the same time after
//     a stop still counts as a new play. The watch emits no
//     app event, and a refused note never fails a frame.
//     With a summary but no player wired the caller keeps
//     noting by hand.
//     A tick also prunes the wired M9.5 typing indicator
//     (M15.1 — one prune() per successful tick, after the
//     session check, so a remote typer who stopped typing
//     expires on a frame and the expiry is forwarded as
//     the app's own kTypingExpired event, at the exact
//     expiry time); a refused prune never fails a frame,
//     the way a refused notifier poll never does — the
//     indicator keeps its records and the expiry surfaces
//     when the app clock catches up. Local typing needs
//     no prune: it is a query off the last keystroke, and
//     the wearer going quiet reads idle on the next read.
//     A tick also ticks the wired M12.4 notifier's toast
//     queue (M16.4 — one tick() per successful tick, after
//     the session check, so an expired toast leaves the
//     queue on a frame instead of waiting for the frame
//     loop to prune it by hand); a refused queue tick
//     never fails a frame, the way a refused notifier poll
//     never does — the queue keeps its toasts and the
//     expiry surfaces when the app clock catches up. The
//     queue's tick emits no events, so there is nothing
//     to forward: an expiry is silent, the toast simply
//     stops being visible.
//     A tick also prunes the wired M12.4 notifier's chat
//     log (M16.5 — one prune() per successful tick, after
//     the session check, so the M4 retention window
//     (300 s) actually runs instead of a quiet log keeping
//     stale lines past it); a refused prune never fails a
//     frame, the way a refused notifier poll never does —
//     the log keeps its lines and the prune surfaces when
//     the app clock catches up. The prune emits no events,
//     so there is nothing to forward: a pruned line simply
//     stops being history, and the read watermark slides
//     with it, so the unread count stays honest. The poll
//     ran first, so a line pruned on this frame was already
//     drained — the missed-messages latch only fires for a
//     line the notifier never saw, the way a cap drop does.
//     A tick also prunes the wired M4 roster (M16.6 — one
//     prune_stale() per successful tick, after the session
//     check, so a stale avatar leaves the roster — and
//     the radar, the friends panel, the voice meter, and
//     the name tags that read it — on a frame instead of
//     waiting for the frame loop to remember it by hand);
//     a refused prune never fails a frame, the way a
//     refused notifier poll never does — the roster keeps
//     its records and the prune surfaces when the app
//     clock catches up. The prune's own events stay on
//     the roster: the app forwards nothing — it owns no
//     avatar-arrival / left event kind — and the leg
//     reads roster->events() after tick(), the way it
//     reads the gate's events, before the next tick's
//     prune clears them. A second prune at the same time
//     drops nothing, so the call is harmless when the
//     frame loop also prunes the roster.
//     A tick also refreshes the wired M8.2 nearby radar
//     (M17.1 — one refresh() per successful tick, after
//     the session check and after the roster prune, with
//     the wired AvatarRig's head_pose(), so the radar's
//     contact list is the frame's own instead of waiting
//     for the frame loop to remember it by hand); a
//     refused refresh never fails a frame, the way a
//     refused roster prune never does — the radar keeps
//     its last contact list and the refresh surfaces on
//     the next frame. The refresh emits no events, so
//     there is nothing to forward. The prune ran first,
//     so a stale avatar the prune just dropped is
//     already gone from the radar's list on this frame;
//     the radar lists whatever roster it was built on,
//     which in practice is the roster the app prunes.
//     A refresh is harmless when the frame loop also
//     refreshes the radar — a second refresh at the same
//     head pose rebuilds the same list.
//   * status_block(now) — the mirror window's block, read
//     live from the wired MirrorStatus (M7.3 + the M11.6
//     voice line); "" when no status is wired. A live
//     read never moves the cached block or its time.
//   * cached_status_block() / status_block_time_s() —
//     the block assembled on the latest successful tick
//     and the time it was assembled at (M12.7): "" / -1
//     before the first tick, while no status is wired, or
//     after the session stops, so the mirror window never
//     shows a stale in-session block. The refresh is once
//     per tick, after the idle tracker and the resumer
//     have advanced, so the login, idle, and voice lines
//     are the frame's own; a block refusal keeps the last
//     good block rather than blanking the mirror.
//   * note_message / note_gesture / note_teleport — the
//     app forwards the session's events to the wired
//     SessionSummary (M13.1): one chat message (sent when
//     from_self, received otherwise), one gesture played,
//     one genuine new teleport (back / forward history
//     navigation is never forwarded). The summary counts
//     them because a live read would undercount — the M4
//     log caps and prunes, the gesture player holds only
//     the gesture playing now, the teleport history is a
//     capped back-stack. A successful stop_session
//     snapshots the summary's block while the clock is
//     still running and keeps it as
//     stopped_summary_block() — the post-logout block for
//     the mirror window — then resets the counters, so
//     the next session starts at 0; start_session resets
//     them too and clears the stopped block. Since M17.3
//     the chat note is the watch's when a notifier is
//     wired, and since M17.4 the gesture note is the
//     watch's when a player is wired — the caller stops
//     calling note_message() / note_gesture() by hand in
//     those cases, and must not call them for an event
//     the watch will see, or it counts twice; with a
//     summary but no notifier / player the caller keeps
//     noting by hand. Since M17.5 the teleport note is
//     the watch's when a teleport panel is wired the
//     same way; with a summary but no panel the caller
//     keeps noting teleports by hand.
//   * open_avatar_details(event) — the app opens the
//     M9.2 avatar details panel for the avatar a M8.3
//     friends-panel click just faced (M13.2): the kFaced
//     event carries the agent id across the open the way
//     the M11.1 router carries the object across the
//     menu, and the open goes through the panel manager
//     when one is wired, so the friends panel closes and
//     the one-open invariant holds. The face turn itself
//     stays the friends panel's — it already turned the
//     rig when it emitted the event — and the mute toggle
//     on the details panel stays local only until the
//     lp_* presence surface exists.
//   * open_keyboard_for_chat(event) /
//     open_keyboard_for_search(event) / close_keyboard()
//     — the app owns the M6 keyboard's openings (M13.6):
//     answering the chat panel's kTypeRequested /
//     kSearchRequested arms the M12.3 dispatch target
//     (chat draft vs search query) and shows the
//     keyboard in one call, so the panel rows never arm
//     the dispatch by hand and a submit can never land
//     on the wrong target because the last opener forgot
//     to re-arm it; closing disarms the target without
//     routing and clears the draft. The keyboard has no
//     visibility flag of its own — "shown" in the logic
//     half means the dispatch target is armed and the
//     draft is fresh, which keyboard_target() /
//     keyboard_is_open() report for the Filament leg to
//     draw. A stop_session disarms the opening too, so a
//     stale target never survives logout. The submit
//     itself stays the dispatch's (M12.3): the keyboard's
//     kSubmitted event carries the text, and the app
//     hands it to the dispatch — the Win32 leg calls
//     submit_text() from that event.
//   * set_chat_scope() / set_chat_whisper_target() — the app owns
//     the M9.6 chat scope (M14.5): the scope the next message goes
//     to, as app calls, so main.cpp stops driving the selector by
//     hand and the M11.6 voice line reads state the app itself
//     keeps current. set_chat_scope() changes the scope (Whisper
//     keeps a listed stored target, otherwise picks the nearest
//     avatar, like the selector itself) and
//     set_chat_whisper_target() picks the whisper target (and
//     flips the scope to Whisper); each emits one app event
//     carrying the scope + target after the change
//     (kChatScopeChanged / kChatScopeTargetChanged), and a set
//     that changes nothing is a no-op success with no event.
//     chat_scope() / chat_scope_target_id() /
//     chat_scope_target_name() / chat_scope_ready_to_send() read
//     the scope without a session. The sets require a session
//     running — the scope is chosen in-world, on the panel the
//     session registers — but a stop never resets it: the choice
//     survives logout, like the mic's mute, and the next session
//     starts on the scope the wearer last picked. The sets are
//     not clock calls: the selector keeps no time, so they take
//     no now_s and never move the app's clock floor. Sending chat
//     with a scope still waits on the lp_* chat surface.
//   * play_gesture() / stop_gesture() — the app owns the M9.4
//     gesture player (M14.6): play / stop as app calls at the
//     app clock, so the mirror window and any non-panel trigger
//     (a Touch shortcut) play a gesture without driving the
//     player by hand, and tick() advances the player once per
//     frame, so a one-shot gesture finishes on a frame and the
//     finish is forwarded as the app's own kGestureFinished
//     event. The player's own events are forwarded as the app's
//     (kGestureStarted / kGestureStopped / kGestureFinished,
//     carrying the gesture and the time it happened at), in the
//     player's own order — a play that replaces a playing
//     gesture forwards the stop for the old one first, then the
//     start for the new one. The calls require a session
//     running — a gesture is the avatar doing something
//     in-world — and they are clock calls: they take a now_s,
//     refuse a non-finite or backwards clock, and move the
//     app's clock floor on success, the way start_session /
//     stop_session / tick do. A stop_session stops a gesture
//     still playing (the avatar leaves the world, so a looping
//     wave must not resume waving in the next session when its
//     tick resumes); the stop is silent — the player's own
//     kStopped carries it, the way the keyboard disarm emits
//     no app event. Sending a gesture to the grid still waits
//     on the lp_* animation surface.
//   * note_local_keystroke() / set_remote_typing() /
//     clear_remote_typing() — the app owns the M9.5 typing
//     indicator (M15.1): the wearer's own typing state, fed
//     from the wired keyboard's draft after every keystroke
//     and after a submit / dismiss, and the remote typers,
//     marked and cleared as app calls, so the mirror window
//     and the in-headset readout read one typing_line()
//     from the app instead of driving the indicator by
//     hand. The remote feed is the shell-side slot the
//     core's typing reports will drive when the lp_*
//     typing surface lands; until then the leg feeds it
//     from the roster's own reports, and the shell invents
//     no typing protocol. tick() prunes the indicator once
//     per frame, so a remote typer who stopped typing
//     expires on a frame and the expiry is forwarded as the
//     app's own kTypingExpired event, at the exact expiry
//     time. A stop_session clears the indicator silently —
//     the typers left the world with the avatar, and the
//     local draft is gone with the keyboard — so no typer
//     survives into the next session. The calls require a
//     session running — typing is in-world, on the keyboard
//     and the roster the session registers — and they are
//     clock calls. The reads never require a session:
//     local_typing() / is_typing() / remote_typing_count()
//     / typing_ids() / typing_line() are pure reads of the
//     indicator, and the mirror window prints the line
//     before login and after logout.
//   * set_nametag_show_tags() / set_nametag_max_distance_m() /
//     set_nametag_speaking_highlight() / reset_nametag_options()
//     — the app owns the M10.7 name-tag options (M15.2):
//     show / hide, the distance cutoff, and the speaking
//     highlight as app calls, so the settings panel's
//     name-tag rows and the mirror window never drive the
//     options by hand. The app takes the M11.2 store, not
//     the bare options: the store owns the options and its
//     setters are the only write-through path, so an app
//     call saves on every change and a store built at
//     startup loads the wearer's last choices — the queue
//     text named a bare NameTagOptions*, but a bare
//     options pointer has no save path and the app's calls
//     would silently stop persisting, which is the gap
//     this item closes (see docs/M15-NAMETAG.md). The
//     options' own events are forwarded as the app's
//     (kNameTagSettingChanged / kNameTagReset, carrying
//     the setting name and the new value). The options are
//     process state, not session state — the tags are read
//     before login and after logout — so the calls do NOT
//     require a session running, the way the mic calls do
//     not, and a stop never touches them: the wearer's tag
//     choices survive logout the way the mic's mute does.
//     They are not clock calls either: the options keep no
//     time, so they take no now_s and never move the app's
//     clock floor. nametag_tag_state_for() is the read the
//     Filament leg calls once per avatar per frame, on the
//     M10.7 contract. The panel's own wiring to the
//     store's options is the leg's follow-up: the panel
//     takes a NameTagOptions* and the store exposes its
//     options read-only, so the leg cannot point the panel
//     at the store's live options without breaking
//     write-through — until that lands, the panel's clicks
//     and the app's calls must not be wired at once.
//   * use_canned_phrase() / set_canned_phrase_target() —
//     the app owns the M10.3 canned phrases (M15.3):
//     use a phrase row as an app call — the phrase drops
//     into the M6 keyboard draft or posts straight to
//     the M4 log as a local echo, whichever target the
//     panel holds — and switch the target as an app call
//     too, so the mirror window's quick replies and any
//     Touch shortcut never drive the panel by hand; the
//     panel's rows still drive it directly on a click,
//     the way the gesture picker's rows still start the
//     player. The panel's own events are forwarded as the
//     app's (kCannedPhraseInserted / kCannedPhraseSent /
//     kCannedPhraseClosed, carrying the phrase and the
//     time), and a target switch emits the app's own
//     kCannedPhraseTargetChanged (the panel emits nothing
//     on a switch). The calls require a session running
//     — a phrase is the wearer speaking in-world — and
//     use_canned_phrase is a clock call; the switch is
//     not: the target is a preference that survives
//     logout, so it switches before login too and never
//     moves the app's clock floor, the way the name-tag
//     options do. A stop never touches the panel: the
//     target the wearer picked survives logout, and the
//     draft is cleared by the keyboard disarm. Sending a
//     phrase to the grid still waits on the lp_* chat
//     surface.
//   * add_custom_phrase() / rename_custom_phrase() /
//     remove_custom_phrase() — the app owns the M16.3
//     custom phrases: add, rename, and remove the wearer's
//     own phrases as app calls through the panel's store,
//     so the mirror window's phrase editor never drives
//     the store by hand. The panel's add / rename / remove
//     emit nothing themselves, so the app emits its own
//     kCustomPhraseAdded / kCustomPhraseRenamed /
//     kCustomPhraseRemoved, carrying the phrase and the
//     custom index. The calls do NOT require a session
//     running — the phrase list is a preference that
//     survives logout, the way the name-tag options do —
//     and they are not clock calls: the store keeps no
//     time, so they take no now_s and never move the app's
//     clock floor. A stop never touches the store: the
//     phrases survive logout the way the mic's mute does,
//     and the next session starts on the same list. A
//     panel with no store wired refuses all three, the
//     way an unwired panel refuses the use calls.
//   * unmute_avatar() / unmute_all() — the app owns the
//     M9.3 mute panel (M15.4): unmute one avatar by id,
//     or unmute the whole set, as app calls, so the mirror
//     window's mute list and any Touch shortcut never drive
//     the panel by hand; the panel's rows still unmute
//     directly on a click, the way the gesture picker's
//     rows still start the player. The panel's own events
//     are forwarded as the app's (kMutePanelUnmuted /
//     kMutePanelUnmutedAll, carrying the id + row name for
//     one unmute, the count for unmute-all). The calls do
//     NOT require a session running — the mute set is local
//     state that survives a drop and a reconnect, the way
//     the mic's mute does — and they are not clock calls:
//     the panel keeps no time, so they take no now_s and
//     never move the app's clock floor. A stop never touches
//     the panel: the mute set survives logout, and the next
//     session starts with the same mutes. The unmutes are
//     direct actions on the panel, not row clicks: they work
//     whether or not the panel is visible, and they cover
//     avatars past the display cap, who have no row to
//     click. Grid-side block / mute still waits on the lp_*
//     presence surface.
//   * toggle_mute() / mute_avatar() — the app owns the
//     details panel's mute toggle (M17.6, the M8.3
//     deferred decision): the friends click already
//     opens the details panel (M13.2), so the toggle
//     lives there, not in a u-zone split of the friends
//     row — the click event carries the release u/v,
//     not the press, so a zone split would key off
//     where the trigger was released. toggle_mute()
//     toggles the details subject's local mute;
//     mute_avatar(id) mutes the subject by id, refusing
//     a non-subject or an already-muted subject. The
//     panel's kMuted / kUnmuted forward as the app's
//     kAvatarMuted / kAvatarUnmuted (id + name), so the
//     mirror window can print "Muted Ada". Like the
//     M15.4 unmutes, neither call requires a session
//     and neither is a clock call; a stop never touches
//     the mute set. Grid-side block / mute still waits
//     on the lp_* presence surface.
//   * feed_local_voice_level() — the app owns the M9.7
//     voice level meter (M15.5): the wearer's mic level
//     fed as an app call, so the frame loop feeds the
//     level once per frame instead of driving the meter
//     by hand, and the live levels read as one app call
//     (voice_level_lines() / loudest_voice_line()) for
//     the mirror window and the in-headset readout. The
//     meter emits no events, so the feed emits none
//     either. The feed does NOT require a session running
//     — the mic is process state, not session state (the
//     way the mic's mute and talk feed are), so the frame
//     loop feeds from launch and the wearer speaks
//     before login — but it IS a clock call: the meter
//     keeps time (its local timeout, its backwards-clock
//     floor), so the feed takes a now_s, refuses a
//     non-finite or backwards clock, and moves the app's
//     clock floor on success, the way play_gesture does.
//     A stop never touches the meter: the local level
//     goes quiet by its own 2 s timeout and the remote
//     levels go stale by the roster's own windows, so
//     the next session reads fresh levels. The reads
//     never require a session either, and never set an
//     error — a missing feed reads as silence (-1.0),
//     and an unwired meter reads as nothing live. The
//     levels themselves still wait on the lp_* voice
//     surface in linkpoint-base, and the app never
//     invents a level: the feed carries the mic's
//     measured level.
//   * set_diagnostics_auto_send() — the app owns the M1
//     diagnostics auto-send toggle (M15.6): the toggle
//     as an app call, so the mirror window's auto-send
//     checkbox never drives the prefs or the reporter by
//     hand. One call moves both halves of the toggle:
//     the persisted choice (the M1 DiagnosticsPrefs,
//     write-through on every change, so the choice
//     survives a relaunch) and the live reporter flag
//     (DiagnosticsReporter::set_enabled, so the reporter
//     and the checkbox agree in the same call instead of
//     at the next launch). startup() applies the
//     persisted value to the reporter too, so the app is
//     the owner of the application step main() performs
//     before the crash marker is restored — that restore
//     still precedes any VrApp, so main()'s ordering
//     stands and startup()'s application is the same
//     value re-applied, not a second decision. Neither
//     half emits events, so the set emits none either.
//     The toggle does NOT require a session running —
//     it is process state, not session state, the way
//     the mic's mute is — and it is not a clock call:
//     neither half keeps time, so it takes no now_s and
//     never moves the app's clock floor. A stop never
//     touches it: the choice survives logout. The
//     transport still waits on the ingest endpoint, and
//     the Win32 leg wiring the checkbox to this call is
//     the next chunk.
//   * clear_chat_search() — the app owns the M10.5
//     filter's clear path (M14.3): one call clears the
//     filter on the chat panel and, when the keyboard is
//     open for a search (M13.6), closes the opening too,
//     so the in-VR clear gesture and the mirror window
//     never clear the filter by hand and a search draft
//     never survives its own clear; a clear while the
//     keyboard is open for a chat draft leaves the
//     keyboard alone. The in-VR clear gesture itself is
//     still not designed — this is the app-callable path
//     the gesture will call.
//   * set_mic_muted() / toggle_mic_muted() /
//     set_mic_mode() / set_mic_talk_held() — the app owns
//     the M10.2 mic (M14.4): mute toggle, talk-button
//     hold, and mode switch as app calls, and the mic's
//     own events are forwarded as the app's, so main.cpp
//     stops driving the mic by hand and the M11.6 voice
//     line reads state the app itself keeps current. The
//     mic is process state, not session state (M10.2 —
//     it survives a drop and a reconnect, and there is
//     no reset), so these calls do NOT require a session
//     running: the wearer mutes before login, and the
//     frame loop feeds the talk button from launch. They
//     are not clock calls either: the mic keeps no time,
//     so they take no now_s and never move the app's
//     clock floor — the talk-button feed rides the frame
//     loop's tick, which already validates the clock.
//     A stop never touches the mic: the mute and the mode
//     the wearer chose survive logout, and a hold left
//     over from a button still down at logout is
//     corrected by the first feed of the next session —
//     the hold is only ever set by the live button feed,
//     never invented by the app.
//   * set_mic_muted() / toggle_mic_muted() /
//     set_mic_mode() persist through the wired store
//     (M16.1): the app owns the M10.2 mic persistence —
//     a successful mute / mode set writes the new choice
//     through to the wired MicStateStore, and startup()
//     applies the persisted muted + mode to the wired
//     mic, so the wearer's choices survive a relaunch the
//     way the comfort settings do. The talk hold is
//     never persisted — it is a live button, not a
//     choice — and a stop never touches the store: the
//     mute and the mode survive logout the way they
//     survive a drop. With no store wired the calls run
//     exactly as before and nothing persists; with a
//     store wired but no mic, the calls still refuse
//     (the mic is the live half, the store only the
//     persisted half) and startup() applies nothing.
//   * register_panels() at session start (M13.3) —
//     start_session registers every wired panel from
//     VrAppPanels with the panel manager (chat through
//     the show/hide form, so opening it still marks the
//     log read), so the one-open invariant holds from
//     the first frame instead of depending on main.cpp
//     remembering to register every panel before the
//     first open. A panel already registered — by hand,
//     or by an earlier session — is skipped, so a
//     stop / start registers nothing twice. With no
//     manager wired nothing registers and the session
//     starts as before.
//   * startup() + the onboarding gate (M13.4) — the app
//     owns the M12.5 gate at launch: startup() runs the
//     gate, and start_session refuses until the gate is
//     open, so the Win32 leg cannot start a session past
//     an unanswered first-run walkthrough by calling
//     start_session first. The gate is fail-closed — it
//     starts blocked, so a start before startup() has
//     run and decided is refused with nothing touched.
//     A Skip opens the gate for the session only, so the
//     next launch offers onboarding again; a persisted
//     completion means startup skips straight to login.
//     With no gate wired startup() is a no-op success
//     and the session starts as before.
// The subsystems are the app's, held as non-owning
// pointers: the play-time session and the idle tracker are
// required (a null either one makes an invalid app — every
// mutating call refuses), the resumer, the panel manager,
// the mirror status, the session summary, the avatar
// details panel, the onboarding gate, the chat-toast
// notifier, the keyboard, the keyboard dispatch, the mic,
// the chat scope selector, the gesture player, the
// typing indicator, the name-tag options store, the
// canned phrases panel, the mute panel, the voice
// level meter, the diagnostics prefs, the diagnostics
// reporter, the mic state store, the social roster,
// the avatar rig, and the nearby radar
// are
// optional
// (each unwired part is simply skipped: no resumer means
// no retries and no password to zero, no panel manager
// means no panel to close, no status means no block, no
// summary means no counts and no post-logout block, no
// details panel means no friends-to-details chain, no
// gate means startup() is a no-op and the session starts
// without the onboarding decision, no notifier means no
// per-frame toast drain and no missed-messages latch, no
// keyboard or dispatch means the keyboard openings refuse
// and the session runs without text entry, no mic means
// the mic calls refuse and the session runs without the
// app driving mute / mode / talk — the mic itself, if the
// caller drives it by hand, still works, no canned phrases
// panel means the phrase calls refuse and the session runs
// without the app driving the quick replies — the panel
// itself, if the caller drives it by hand, still works, no
// mute panel means the unmute calls refuse and the session
// runs without the app driving the mute list — the panel
// itself, if the caller drives it by hand, still works, no
// roster means no per-frame staleness prune and the session
// runs with the roster the frame loop prunes by hand, no
// rig or no radar means no per-frame radar refresh and the
// session runs with the radar the frame loop refreshes by
// hand — the radar itself, if the caller drives it by hand,
// still works).
// The panels in VrAppPanels are optional the same way:
// a null entry is never registered. When the details panel
// is wired only through VrAppPanels (the trailing details
// argument left null), it fills the open chain too — the
// struct is the one place the caller lists the panels, and
// the app does not make the caller name the details panel
// twice to get both halves of M13.2 / M13.3. The chat scope
// selector fills the app's scope calls the same way: when it
// is wired only through VrAppPanels (the trailing scope
// argument left null), it is the selector the app drives —
// the caller names it once, in the struct, and gets both the
// panel registration (M13.3) and the scope ownership
// (M14.5); a trailing selector, when one is given, wins.
// The gesture player fills the same way again (M14.6):
// when it is wired only through the picker panel in
// VrAppPanels (the trailing player argument left null), the
// player behind the picker is the player the app drives —
// the caller names it once, in the panel, and gets both the
// panel registration (M13.3) and the gesture ownership; a
// trailing player, when one is given, wins. A picker panel
// with no player behind it fills nothing — the app simply
// has no player wired, and the gesture calls refuse.
// A wired summary must be built on the play-time session's
// own clock — the app's time line is that clock's — so a
// summary on any other clock (or on no clock) makes an
// invalid app too. The app never owns a subsystem and never
// outlives them — the caller keeps them alive for the app's
// lifetime.
// The clock is the codebase's double now_s (monotonic
// caller clock, seconds): every mutating call refuses a
// non-finite or negative time, a time earlier than the
// latest time already seen, a start while a session is
// already running, a stop / tick with no session running —
// each leaves the state untouched and sets last_error,
// except the stop_session note below. A refused call
// emits no events; a successful call clears events()
// first and then pushes that call's events, so events()
// always reads as "what this call did".
// stop_session's one partial case: the panel is closed
// (the keyboard opening disarmed, M13.6, and a playing
// gesture stopped, M14.6) before the play-time session stops, and a play-time refusal after
// a good clock is only reachable when
// something outside the app drove the play-time clock
// past now_s — the app's own calls can never do that.
// In that case stop_session returns false with
// last_error set, the panel stays closed (a closed panel
// is reopened by the app, not rolled back) and the
// keyboard stays disarmed (a disarmed target is re-armed
// by the app, not restored), the resumer
// is NOT stopped, and the session is still running per
// the play-time clock — the caller retries with a later
// time. In practice the branch is defensive.
// Nothing here calls OpenXR, nothing renders, and nothing
// talks to the grid except through the subsystems it
// drives (the resumer's login replay). All of it is
// UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
// Windows + Rift run proves it against a real headset,
// and UNVERIFIED-AGAINST-REAL-DLL until proven against
// live grid data.
#pragma once

#include <functional>
#include <string>
#include <vector>

#include "linkpoint_oculus/diagnostics.h"
#include "linkpoint_oculus/diagnostics_prefs.h"
#include "linkpoint_oculus/xr_avatar_details.h"
#include "linkpoint_oculus/xr_canned_phrases.h"
#include "linkpoint_oculus/xr_chat_panel.h"
#include "linkpoint_oculus/xr_chat_scope.h"
#include "linkpoint_oculus/xr_chat_toast.h"
#include "linkpoint_oculus/xr_friends_panel.h"
#include "linkpoint_oculus/xr_gesture.h"
#include "linkpoint_oculus/xr_gesture_picker.h"
#include "linkpoint_oculus/xr_help_panel.h"
#include "linkpoint_oculus/xr_idle.h"
#include "linkpoint_oculus/xr_keyboard.h"
#include "linkpoint_oculus/xr_keyboard_dispatch.h"
#include "linkpoint_oculus/xr_mic.h"
#include "linkpoint_oculus/xr_mic_store.h"
#include "linkpoint_oculus/xr_mirror_status.h"
#include "linkpoint_oculus/xr_mute_panel.h"
#include "linkpoint_oculus/xr_nametag_panel.h"
#include "linkpoint_oculus/xr_nametag_store.h"
#include "linkpoint_oculus/xr_onboarding.h"
#include "linkpoint_oculus/xr_onboarding_gate.h"
#include "linkpoint_oculus/xr_panel_manager.h"
#include "linkpoint_oculus/xr_play_time_session.h"
#include "linkpoint_oculus/xr_radar.h"
#include "linkpoint_oculus/xr_region_panel.h"
#include "linkpoint_oculus/xr_rig.h"
#include "linkpoint_oculus/xr_session_resume.h"
#include "linkpoint_oculus/xr_session_summary.h"
#include "linkpoint_oculus/xr_settings_panel.h"
#include "linkpoint_oculus/xr_social.h"
#include "linkpoint_oculus/xr_teleport_panel.h"
#include "linkpoint_oculus/xr_typing.h"
#include "linkpoint_oculus/xr_voice_levels.h"

namespace lpoculus {

// --- App events -------------------------------------------------------
// One event per transition this call made, in order.
// kSessionStarted / kSessionStopped carry idle_s 0.
// kWentAway carries the idle seconds at the transition;
// kReturned carries the idle seconds the return ended
// (the idle tracker's own numbers, forwarded).
// kDiagnosticsFlushRequested carries idle_s 0: a
// successful stop_session asked for the M1 flush (the
// request only — the background thread sends the
// reports, so the event never means "sent").
// kMicMuted / kMicUnmuted / kMicTalkStarted /
// kMicTalkStopped / kMicModeChanged are the M10.2 mic's
// own events forwarded as the app's (M14.4): the action
// first, then the live change it caused, in the mic's own
// order — the same order the mic's events() holds them in.
// kChatScopeChanged / kChatScopeTargetChanged are the
// M9.6 scope's changes as the app's own events (M14.5):
// the selector's set_* paths emit nothing themselves, so
// the app emits the change — the scope + whisper target
// after the call, in the scope / agent_id / name fields.
// A set that changes nothing emits no event.
// kGestureStarted / kGestureStopped / kGestureFinished are
// the M9.4 player's own events forwarded as the app's
// (M14.6): the gesture and the time it happened at, in the
// gesture / at_s fields, in the player's own order — a play
// that replaces a playing gesture forwards the stop for the
// old one first, then the start for the new one, and a
// finish carries the exact end time (start + duration), not
// the tick's time.
// kTypingStarted / kTypingStopped / kTypingExpired are the
// M9.5 indicator's own events forwarded as the app's
// (M15.1): the avatar id and the time it happened at, in
// the agent_id / at_s fields, in the indicator's own order
// — an expiry carries the exact expiry time (last report +
// remote_timeout_s), not the tick's time. Local typing
// changes emit no events (the keyboard already reports the
// keystrokes), so there is no local-typing app event.
// kNameTagSettingChanged / kNameTagReset are the M10.7
// options' own events forwarded as the app's (M15.2): the
// setting name and the new value, in the setting / value
// fields, in the options' own order — a reset carries an
// empty setting and value 0. The options emit on every
// successful set, even a set of the value already held, so
// the app forwards that too: the options are the authority
// on what changed, and the app never second-guesses them.
// kCannedPhraseInserted / kCannedPhraseSent /
// kCannedPhraseClosed are the M10.3 panel's own events
// forwarded as the app's (M15.3): the phrase that was
// inserted / sent, in the text field, and the time it
// happened at, in at_s — a close carries an empty text.
// kCannedPhraseTargetChanged is the app's own event for a
// target switch (M15.3): the panel emits nothing on a
// switch, so the app emits the change — the target after
// the call, in the target field — the way it emits the
// scope change the selector never reports (M14.5). A
// switch to the target already held is a no-op success
// with no event.
// kMutePanelUnmuted / kMutePanelUnmutedAll are the M9.3
// panel's own events forwarded as the app's (M15.4): the
// avatar id and the name shown on the row, in the
// agent_id / name fields, for one unmute; the count of
// avatars unmuted, in the count field, for unmute-all.
// kCustomPhraseAdded / kCustomPhraseRenamed /
// kCustomPhraseRemoved are the app's own events for a
// custom phrase change (M16.3): the panel's add / rename /
// remove emit nothing themselves, so the app emits the
// change — the phrase in the text field (for a rename, the
// new phrase; for a remove, the removed phrase) and the
// custom index in the count field (for an add, the new
// phrase's index) — the way it emits the scope change the
// selector never reports (M14.5).
enum class VrAppEventKind : int {
    kSessionStarted = 0,
    kSessionStopped = 1,
    kWentAway = 2,
    kReturned = 3,
    kDiagnosticsFlushRequested = 4,
    kToastPosted = 5,
    kMicMuted = 6,
    kMicUnmuted = 7,
    kMicTalkStarted = 8,
    kMicTalkStopped = 9,
    kMicModeChanged = 10,
    kChatScopeChanged = 11,
    kChatScopeTargetChanged = 12,
    kGestureStarted = 13,
    kGestureStopped = 14,
    kGestureFinished = 15,
    kTypingStarted = 16,
    kTypingStopped = 17,
    kTypingExpired = 18,
    kNameTagSettingChanged = 19,
    kNameTagReset = 20,
    kCannedPhraseInserted = 21,
    kCannedPhraseSent = 22,
    kCannedPhraseClosed = 23,
    kCannedPhraseTargetChanged = 24,
    kMutePanelUnmuted = 25,
    kMutePanelUnmutedAll = 26,
    kCustomPhraseAdded = 27,
    kCustomPhraseRenamed = 28,
    kCustomPhraseRemoved = 29,
    kAvatarMuted = 30,
    kAvatarUnmuted = 31,
};

struct VrAppEvent {
    VrAppEventKind kind = VrAppEventKind::kSessionStarted;
    double idle_s = 0.0;
    // The toast text for kToastPosted (the truncated
    // "Name: message" label the notifier posted); the phrase
    // for kCannedPhraseInserted / kCannedPhraseSent and for
    // the custom-phrase events; empty for every other kind.
    std::string text;
    // The scope after the change, for kChatScopeChanged /
    // kChatScopeTargetChanged; kNearby for every other kind.
    ChatScope scope = ChatScope::kNearby;
    // The whisper target id after the change, for
    // kChatScopeChanged / kChatScopeTargetChanged; the
    // avatar id for kTypingStarted / kTypingStopped /
    // kTypingExpired (M15.1), for kMutePanelUnmuted
    // (M15.4), and for kAvatarMuted / kAvatarUnmuted
    // (M17.6); empty for every other kind (and for a
    // scope with no target).
    std::string agent_id;
    // The whisper target name after the change, for
    // kChatScopeChanged / kChatScopeTargetChanged; the
    // avatar name for kMutePanelUnmuted and for
    // kAvatarMuted / kAvatarUnmuted; empty for every
    // other kind (and for a scope with no target).
    std::string name;
    // The gesture for kGestureStarted / kGestureStopped /
    // kGestureFinished; kInvalid for every other kind.
    GestureKind gesture = GestureKind::kInvalid;
    // The time the gesture event happened at, for
    // kGestureStarted / kGestureStopped /
    // kGestureFinished (for kGestureFinished, the exact
    // end time, start + duration — the tick may have
    // landed after it); the time the typing event
    // happened at, for kTypingStarted / kTypingStopped /
    // kTypingExpired (for kTypingExpired, the exact expiry
    // time, last report + remote_timeout_s — the tick may
    // have landed after it); 0 for every other kind.
    double at_s = 0.0;
    // The setting name for kNameTagSettingChanged
    // ("show_tags" / "max_distance_m" /
    // "speaking_highlight"); empty for every other kind
    // (and for kNameTagReset).
    std::string setting;
    // The new value for kNameTagSettingChanged (bools as
    // 0 / 1; max_distance_m the plain value); 0 for every
    // other kind (and for kNameTagReset).
    double value = 0.0;
    // The phrase target after the change, for
    // kCannedPhraseTargetChanged; kDraft for every other
    // kind. (The text field carries the phrase for
    // kCannedPhraseInserted / kCannedPhraseSent and for
    // the custom-phrase events; see the enum comment.)
    PhraseTarget target = PhraseTarget::kDraft;
    // The count of avatars unmuted, for
    // kMutePanelUnmutedAll; the custom phrase index, for
    // kCustomPhraseAdded / kCustomPhraseRenamed /
    // kCustomPhraseRemoved; 0 for every other kind.
    std::size_t count = 0;
};

// --- App hooks --------------------------------------------------------
// request_diagnostics_flush: the app asks for the M1
// queued reports to be sent — on the background thread
// (mirror_window's flush_reports_async), never on the
// teardown path itself. May be empty: an unwired app
// stops the session without requesting a flush, and
// emits no flush event. Both teardown paths (this app
// and LogoutFlow::confirm) may request the flush for
// one logout: a flush on an empty queue sends nothing,
// and two overlapping flushes can at most re-POST one
// report (the ingest dedupes by id), so the double
// request is benign.
struct VrAppHooks {
    std::function<void()> request_diagnostics_flush;
};

// --- The panels the app registers -------------------------------------
// VrAppPanels: the thirteen plain in-VR panels the app knows
// (M13.3) — settings, teleport, chat, friends, help, mute,
// gesture picker, canned phrases, region, name tags, chat scope,
// avatar details, onboarding. Every pointer is optional (null
// means that panel is not wired, and the app simply never
// registers it); the caller keeps the panels alive for the
// app's lifetime, the same as every other subsystem. LogoutFlow
// and ObjectContextMenu stay outside by design — they open with
// a mode / an object, which open(id) cannot express (see
// xr_panel_manager.h) — so they are not in this struct.
struct VrAppPanels {
    SettingsPanel* settings = nullptr;
    TeleportPanel* teleport = nullptr;
    ChatPanel* chat = nullptr;
    FriendsPanel* friends = nullptr;
    HelpPanel* help = nullptr;
    MutePanel* mute = nullptr;
    GesturePickerPanel* gesture_picker = nullptr;
    CannedPhrasesPanel* canned_phrases = nullptr;
    RegionInfoPanel* region = nullptr;
    NameTagPanel* name_tags = nullptr;
    ChatScopeSelector* chat_scope = nullptr;
    AvatarDetailsPanel* avatar_details = nullptr;
    OnboardingFlow* onboarding = nullptr;
};

// --- The app ----------------------------------------------------------
// Owns the in-world session lifecycle and the per-frame
// heartbeat over the subsystems the caller hands it.
// The play-time session and the idle tracker are
// required; the resumer, the panel manager, the mirror
// status, the session summary, the avatar details
// panel, the onboarding gate, the chat-toast
// notifier, the keyboard, the keyboard dispatch, the
// mic, the chat scope selector, the gesture player,
// the typing indicator, the name-tag options store,
// the canned phrases panel, the mute panel, the voice
// level meter, the diagnostics prefs, the diagnostics
// reporter, the mic state store, the social roster,
// the avatar rig, and the nearby radar
// are optional (null means unwired). The panels in
// VrAppPanels are optional the same way (see the file
// comment). A wired summary must be built on the
// play-time session's own clock (see the file comment).
// A wired gate must be valid — a gate on an invalid
// flow makes an invalid app, fail-closed, the same as
// a mis-wired summary. A wired notifier must be valid
// too — a notifier on a null log or queue makes an
// invalid app the same way. A wired dispatch must be
// valid too — a dispatch with neither destination
// makes an invalid app the same way. A wired keyboard
// must have a valid config — a keyboard whose
// max_chars is outside [1, 4096] makes an invalid app
// the same way, since its keys would refuse every
// press. A wired scope selector must be valid too —
// a selector on a null roster or rig makes an invalid
// app the same way. The mic is always valid — it keeps no clock
// and no pointers — so a wired mic never makes an
// invalid app. The gesture player is always valid too —
// it keeps no pointers and has no invalid state — so a
// wired player never makes an invalid app. A wired
// typing indicator must have a valid config too — a
// config outside the M9.5 ranges makes an invalid app,
// the way a wired keyboard with a bad config does. A wired
// name-tag store is always valid — it keeps no invalid
// state and its setters gate every value — so a wired store
// never makes an invalid app, the way a wired mic never does.
// A wired mic state store is always valid too — it keeps no
// invalid state and its mode setter gates the value — so a
// wired store never makes an invalid app either.
// A wired canned phrases panel must be valid too — a panel
// on an invalid UiPanel or with no usable destination makes
// an invalid app, the way a wired notifier or dispatch
// does. The panel fills from VrAppPanels the same way the
// gesture player fills from the picker (M14.6): when it is
// wired only through the panels struct (the trailing panel
// argument left null), it is the panel the app drives —
// the caller names it once, in the struct, and gets both
// the panel registration (M13.3) and the phrase ownership
// (M15.3); a trailing panel, when one is given, wins. A
// panels struct with no canned phrases panel fills nothing
// — the app simply has no panel wired, and the phrase calls
// refuse. A wired mute panel must be valid too — a panel on
// a null roster, a bad config, or an invalid UiPanel makes
// an invalid app, the way a wired canned phrases panel does.
// The panel fills from VrAppPanels the same way the canned
// phrases panel does (M15.3): when it is wired only through
// the panels struct (the trailing panel argument left null),
// it is the panel the app drives — the caller names it once,
// in the struct, and gets both the panel registration (M13.3)
// and the mute ownership (M15.4); a trailing panel, when one
// is given, wins. A panels struct with no mute panel fills
// nothing — the app simply has no panel wired, and the unmute
// calls refuse. A wired voice level meter must be valid too —
// a meter on a null roster or with a bad config makes an
// invalid app, the way a wired mute panel does. The meter is
// a readout view, not a UiPanel, so it is not in VrAppPanels
// and there is no fill rule: the caller hands it as the
// trailing argument, the way the typing indicator is handed
// (M15.1). A wired diagnostics prefs is always valid —
// it keeps no invalid state and its setter gates nothing
// (only the exact "auto_send=0" disables) — so a wired
// prefs never makes an invalid app, the way a wired mic
// never does. A wired diagnostics reporter is always valid
// too — it keeps no invalid state — so a wired reporter
// never makes an invalid app either. The prefs is the
// toggle's home: the queue text named only a
// DiagnosticsPrefs*, but the toggle has two halves — the
// persisted choice and the live reporter flag — and the
// app call must move both in one call, or the mirror
// checkbox and the reporter disagree until the next
// launch; the reporter is the second trailing argument
// (see docs/M15-DIAGNOSTICS-AUTO-SEND.md). Neither half
// is in VrAppPanels: neither is a panel, and there is no
// fill rule — the caller hands both as trailing
// arguments, the way the meter is handed (M15.5). A wired
// mic state store is always valid too — it keeps no
// invalid state and its mode setter gates the value — so
// a wired store never makes an invalid app, the way a
// wired prefs never does. The store is the mic's
// persisted half: the queue text named only the store,
// because the live half (the MicState) is already wired
// from M14.4 — the app call moves both in one call, and
// startup() applies the persisted muted + mode to the
// mic (see docs/M16-MIC-PERSISTENCE.md). The store is
// not in VrAppPanels either: it is not a panel, and
// there is no fill rule — the caller hands it as the
// trailing argument, the way the prefs is handed
// (M15.6). A wired roster must be valid too — a roster
// with a bad config makes an invalid app, the way a
// wired typing indicator with a bad config does (the
// prune would refuse every frame, so the mis-wiring
// fails closed at construction instead of silently
// never pruning). The roster fills from the first wired
// panel that holds one (M16.6): the trailing argument
// wins; otherwise the friends panel's roster, then the
// mute panel's, then the scope selector's, then the
// avatar details panel's — in VrAppPanels order, so the
// caller names the roster once, in the panel, and gets
// both the panel and the prune, the way the scope
// selector and the gesture player fill (M14.5 / M14.6);
// a panel with a null roster fills nothing, and the
// search moves on. The meter's roster never fills —
// it is const, a read-only view — and neither does the
// radar's, the resumer's, or the status's: none of them
// is a panel the app registers. See
// docs/M16-ROSTER-PRUNE.md. A wired radar must be valid
// too — a radar on a null roster or store, or with a bad
// config, makes an invalid app, the way a wired roster
// with a bad config does (the refresh would refuse every
// frame, so the mis-wiring fails closed at construction
// instead of silently never refreshing). A wired rig
// never makes an invalid app — AvatarRig keeps no
// invalid state and head_pose() refuses only a null out,
// which the app never passes — the way a wired mic
// never does. The rig fills from the first wired panel
// that holds one (M17.1): the trailing argument wins;
// otherwise, in VrAppPanels order, the teleport panel's
// rig, then the friends panel's, then the region
// panel's, then the scope selector's (the trailing
// selector when one was given, else the struct's), then
// the avatar details panel's (the same way) — so the
// caller names the rig once, in the panel, and gets
// both the panel and the radar refresh, the way the
// roster fills (M16.6); a panel with a null rig fills
// nothing, and the search moves on. The radar is a
// readout view, not a UiPanel, so it is not in
// VrAppPanels and there is no fill rule for it: the
// caller hands it as the trailing argument, the way the
// meter is handed (M15.5). See docs/M17-RADAR-REFRESH.md.
class VrApp {
public:
    VrApp(PlayTimeSession* play_time, IdleTracker* idle,
          SessionResumer* resumer = nullptr,
          PanelManager* panels = nullptr,
          MirrorStatus* status = nullptr,
          const VrAppHooks& hooks = VrAppHooks(),
          SessionSummary* summary = nullptr,
          AvatarDetailsPanel* details = nullptr,
          const VrAppPanels& wired = VrAppPanels(),
          OnboardingGate* gate = nullptr,
          ChatToastNotifier* notifier = nullptr,
          VrKeyboard* keyboard = nullptr,
          KeyboardDispatch* dispatch = nullptr,
          MicState* mic = nullptr,
          ChatScopeSelector* scope = nullptr,
          GesturePlayer* player = nullptr,
          TypingIndicator* typing = nullptr,
          NameTagOptionsStore* nametag_store = nullptr,
          CannedPhrasesPanel* phrases = nullptr,
          MutePanel* mute = nullptr,
          VoiceLevelMeter* meter = nullptr,
          DiagnosticsPrefs* diag_prefs = nullptr,
          DiagnosticsReporter* diag_reporter = nullptr,
          MicStateStore* mic_store = nullptr,
          SocialRoster* roster = nullptr,
          AvatarRig* rig = nullptr,
          NearbyRadar* radar = nullptr)
        : play_time_(play_time),
          idle_(idle),
          resumer_(resumer),
          panels_(panels),
          status_(status),
          hooks_(hooks),
          summary_(summary),
          details_(details != nullptr ? details : wired.avatar_details),
          wired_panels_(wired),
          gate_(gate),
          notifier_(notifier),
          keyboard_(keyboard),
          dispatch_(dispatch),
          mic_(mic),
          scope_(scope != nullptr ? scope : wired.chat_scope),
          player_(player != nullptr
                      ? player
                      : (wired.gesture_picker != nullptr
                             ? wired.gesture_picker->player()
                             : nullptr)),
          typing_(typing),
          nametag_store_(nametag_store),
          phrases_(phrases != nullptr ? phrases : wired.canned_phrases),
          mute_(mute != nullptr ? mute : wired.mute),
          meter_(meter),
          diag_prefs_(diag_prefs),
          diag_reporter_(diag_reporter),
          mic_store_(mic_store),
          roster_(resolve_roster(roster, wired, scope_, details_)),
          rig_(resolve_rig(rig, wired, scope_, details_)),
          radar_(radar),
          valid_(play_time != nullptr && idle != nullptr &&
                 (summary == nullptr ||
                  (summary->is_valid() &&
                   summary->clock() == play_time->clock())) &&
                 (gate == nullptr || gate->is_valid()) &&
                 (notifier == nullptr || notifier->is_valid()) &&
                 (keyboard == nullptr ||
                  valid_keyboard_config(keyboard->config())) &&
                 (dispatch == nullptr || dispatch->is_valid()) &&
                 (scope_ == nullptr || scope_->is_valid()) &&
                 (typing == nullptr ||
                  valid_typing_config(typing->config())) &&
                 (phrases_ == nullptr || phrases_->is_valid()) &&
                 (mute_ == nullptr || mute_->is_valid()) &&
                 (meter_ == nullptr || meter_->is_valid()) &&
                 (roster_ == nullptr ||
                  valid_social_config(roster_->config())) &&
                 (radar_ == nullptr || radar_->is_valid())) {}

    // True when the app was built on a live play-time
    // session and idle tracker. False apps refuse every
    // mutating call.
    bool is_valid() const { return valid_; }

    // True while an in-world session is running (the
    // play-time session's own flag). False on an invalid
    // app.
    bool is_running() const {
        return valid_ ? play_time_->is_running() : false;
    }

    // Decide once at launch (M13.4): run the wired
    // onboarding gate, so the first-run walkthrough runs
    // before the first login when it still needs to, and
    // the session starts straight away when the completion
    // is already persisted. With no gate wired this is a
    // harmless no-op that returns true — no onboarding is
    // wired, so there is nothing to decide. Refuses on an
    // invalid app, or when the gate itself refuses (a
    // second startup while onboarding runs, or a flow
    // that refuses to start) — the gate stays as it was,
    // last_error set from the gate, no event. A second
    // startup on an already open gate is a harmless no-op
    // that returns true. Not a clock call: it never moves
    // the app's clock floor, and it emits no app event
    // (the gate's own events carry the transition — the
    // kStarted / kCompleted / kSkipped the startup or a
    // later update produced). On the success path
    // startup() also applies the persisted mic state
    // (M16.1): when a MicStateStore and a MicState are
    // both wired, the stored muted + mode are applied to
    // the mic, so a relaunch comes back on the wearer's
    // last choices instead of open and unmuted — silently,
    // the way the diagnostics application is silent (the
    // mic's own events carry the change, no app event).
    bool startup();

    // Start the in-world session at now_s: notes activity
    // on the idle tracker (a fresh session starts active),
    // then starts the play-time session. Before either,
    // registers every wired panel from VrAppPanels with
    // the panel manager (M13.3 — the one-open invariant
    // from the first frame; a panel already registered is
    // skipped, so a stop / start registers nothing twice,
    // and with no manager wired nothing registers). Refuses on an
    // invalid app, a bad / backwards clock, or a session
    // already running — the play-time session untouched,
    // last_error set, no event. Before either, refuses
    // while the wired onboarding gate is not open (M13.4 —
    // a start before startup() has run and decided, or
    // while the walkthrough is still showing), with the
    // panels unregistered and the session untouched.
    // A registration refusal
    // (unreachable for a real panel — the manager refuses
    // only a double registration, which the skip already
    // covers, or a null callback) also
    // refuses before the play-time session starts. An idle reset refusal (only
    // reachable when something outside the app drove the
    // idle clock) also refuses, before the play-time
    // session starts. Resyncs the wired chat-toast
    // notifier (M14.1 — the toast stream starts fresh at
    // the log's current end, so history never toasts as if
    // it just arrived and a missed latch from the last
    // session is cleared) after the idle reset and before
    // the play-time start, so a refusal leaves the session
    // untouched. The refusal is unreachable for a valid
    // app — resync refuses only on an invalid notifier,
    // which the constructor already rejects — so the
    // branch is defensive. With no notifier wired the
    // start runs as before. On success resets the session
    // summary's counters (M13.1 — a new session starts at
    // 0) and clears the stopped summary block from the
    // last session, and emits one kSessionStarted.
    bool start_session(double now_s);

    // Stop the running session at now_s, in the M7.4
    // teardown order: close the open panel (when a panel
    // manager is wired and a panel is open), close the
    // keyboard opening (M13.6 — disarm the dispatch target
    // and clear the draft, so a stale target never survives
    // logout), stop the
    // play-time session (which writes the finished
    // session back to the store), stop the resumer (which
    // zeroes the stored password), request the M1
    // diagnostics flush (when the hook is wired — the
    // request runs on the background thread, never here).
    // A successful stop also clears the cached status
    // block (M12.7) and snapshots the session summary's
    // block (M13.1 — built while the clock is still
    // running, so the time line reads the live elapsed)
    // as the stopped summary block, then resets the
    // summary's counters. Refuses on an invalid app, a bad /
    // backwards clock, or no session running — the
    // subsystems untouched, last_error set, no event, and
    // no flush requested, and the cached block and the
    // stopped summary block untouched.
    // See the header comment for the one partial case (a
    // play-time refusal after the panel closed). On
    // success emits kSessionStopped, then
    // kDiagnosticsFlushRequested when the hook ran.
    bool stop_session(double now_s);

    // The per-frame heartbeat at now_s: when had_input is
    // true the frame had controller input and activity is
    // noted on the idle tracker; when false the tracker
    // advances instead. The resumer's retry schedule
    // advances when one is wired. The wired chat-toast
    // notifier is polled once (M13.5 — one drain of the
    // chat log into the toast queue per frame), and the
    // toasts it posted are forwarded as the app's own
    // kToastPosted events, in order, after the idle
    // events. The wired onboarding gate is polled once
    // too (M14.2 — one update() per tick that passes
    // validation, before the session check, so the frame
    // loop's ticks drive the gate open the moment the
    // flow hides, while onboarding runs and no session
    // exists yet, as well as once per successful tick
    // while a session runs). Refuses on an invalid app,
    // a bad / backwards clock, or no session running —
    // the subsystems untouched except the gate poll,
    // last_error set, no event. A resumer tick refusal
    // (its own clock) is ignored — the retry schedule is
    // the resumer's business and never fails a frame. A
    // notifier poll refusal is ignored the same way —
    // the notifier keeps its place at the refused message
    // and retries it on the next frame, so a toast-post
    // refusal never fails a frame either. A gate update
    // refusal is ignored the same way — the gate stays
    // as it was and its error stays on the gate, so a
    // blocked gate (startup() never ran) never fails a
    // frame or leaks its error into the app's last_error.
    // The gate's own events carry the open transition
    // (kCompleted / kSkipped); the app emits no event
    // for it, and the leg reads gate->events() after
    // tick() on the opening frame, before the next tick's
    // update clears them. On success forwards the idle
    // tracker's away / returned transitions as the app's
    // own kWentAway / kReturned events (a quiet frame
    // emits nothing), then refreshes the cached status
    // block (M12.7) — a refused tick leaves the cached
    // block untouched, and a block refusal keeps the
    // last good block rather than blanking the mirror.
    bool tick(double now_s, bool had_input);

    // The mirror window's status block at now_s, read live
    // from the wired MirrorStatus — the six lines in
    // order, joined with '\n'. "" when no status is wired
    // or the block refuses the clock (last_error set from
    // the status's own error). A read-only call: it never
    // moves the app's clock floor, and it never moves the
    // cached block — only tick() refreshes the cache.
    std::string status_block(double now_s) const;

    // The block assembled on the latest successful tick
    // (M12.7) — what the mirror window paints while the
    // headset runs, so it never re-reads live mid-frame
    // and never shows a block older than the last frame.
    // "" before the first tick, while no status is wired,
    // or after the session stops (stop_session clears
    // it). A read-only call.
    const std::string& cached_status_block() const {
        return cached_status_block_;
    }

    // The now_s the cached block was assembled at, or -1
    // before the first tick, while no status is wired, or
    // after the session stops. A read-only call.
    double status_block_time_s() const { return cached_status_time_s_; }

    // Forward one chat message to the session summary
    // (M13.1): sent when from_self is true, received
    // otherwise. Refuses on an invalid app, with no
    // summary wired, or with no session running — the
    // counters untouched, last_error set. A forward is
    // not a clock call: it never moves the app's clock
    // floor, and it emits no app event. Since M17.3 the
    // per-frame watch owns this note whenever a notifier
    // is wired — the caller must not call this for a line
    // the watch will see, or the line counts twice — and
    // this call remains the path only when no notifier is
    // wired, where there is no drain for the watch to ride.
    bool note_message(bool from_self);
    // Forward one gesture played to the session summary.
    // Refuses on an invalid app, with no summary wired,
    // with no session running, or on an invalid kind —
    // the counters untouched, last_error set. Not a clock
    // call: it never moves the app's clock floor, and it
    // emits no app event. Since M17.4 the per-frame watch
    // owns this note whenever a player is wired — the
    // caller must not call this for a play the watch will
    // see, or the play counts twice — and this call
    // remains the path only when no player is wired,
    // where there is no player for the watch to read.
    bool note_gesture(GestureKind kind);
    // Forward one genuine new teleport to the session
    // summary. Back / forward history navigation is not a
    // new teleport — the app never calls this for it.
    // Refuses on an invalid app, with no summary wired,
    // or with no session running — the counters untouched,
    // last_error set. Not a clock call: it never moves
    // the app's clock floor, and it emits no app event.
    // Since M17.5 the per-frame watch owns this note
    // whenever a teleport panel is wired — the caller
    // must not call this for a panel teleport the watch
    // will see, or it counts twice — and this call
    // remains the path only when no panel is wired.
    bool note_teleport();

    // Open the avatar details panel for the avatar a
    // friends-panel click just faced (M13.2): the kFaced
    // event carries the agent id across the open, and the
    // open goes through the panel manager when one is
    // wired, so the friends panel closes and the
    // one-open invariant holds. The details panel opens
    // first, so the subject is set: a refusal (the
    // avatar left the roster since the click, or a
    // non-kFaced event) leaves the friends panel open
    // and the manager untouched. With a manager wired
    // the details panel must already be registered with
    // it — registration is M13.3's job — so an
    // unregistered id refuses before anything opens,
    // rather than opening outside the manager. With no
    // manager wired the details panel opens directly
    // and the friends panel stays as it was. Refuses on
    // an invalid app, with no details panel wired, or
    // with no session running — the panels untouched,
    // last_error set. Not a clock call: it never moves
    // the app's clock floor, and it emits no app event
    // (the details panel's own kOpened and the
    // manager's kClosed / kOpened carry the open).
    bool open_avatar_details(const FriendsPanelEvent& event);

    // Open the keyboard for a chat draft (M13.6): answer
    // the chat panel's kTypeRequested — arm the dispatch's
    // chat target and show the keyboard in one call, so the
    // Type row never arms the dispatch by hand. The draft
    // starts fresh: a stale draft from a dismissed opening
    // never leaks into the new one. Refuses on an invalid
    // app, with no keyboard or dispatch wired, with no
    // session running, or on any event but kTypeRequested
    // (a kSearchRequested routed here is a caller bug, not
    // a chat opening) — the dispatch target and the draft
    // untouched, last_error set. A dispatch refusal (a
    // target already armed, no chat log) refuses the same
    // way, with last_error from the dispatch. Not a clock
    // call: it never moves the app's clock floor, and it
    // emits no app event (the dispatch's own kTargetOpened
    // carries the arming).
    bool open_keyboard_for_chat(const ChatPanelEvent& event);
    // Open the keyboard for a search query (M13.6): answer
    // the chat panel's kSearchRequested — arm the dispatch's
    // search target and show the keyboard in one call, so
    // the Search row never arms the dispatch by hand. The
    // same fresh-draft rule, the same refusals (any event
    // but kSearchRequested, a target already armed, no
    // filter or an invalid one), the same no-event rule.
    bool open_keyboard_for_search(const ChatPanelEvent& event);

    // Close the keyboard (M13.6): disarm the dispatch
    // target without routing and clear the draft, for when
    // the keyboard was dismissed or the panel closed by
    // another path (the dismiss key, the panel manager
    // closing the keyboard panel) — the M12.3 expectation
    // that a stale target never survives a panel close.
    // Closing with no target armed succeeds with no event
    // (nothing was open); the draft is still cleared, so a
    // half-typed draft never survives a dismiss either.
    // Refuses only on an invalid app, or when neither a
    // keyboard nor a dispatch is wired (there is nothing
    // to close). Unlike the other session methods it does
    // NOT require a session running: closing is idempotent
    // cleanup, and stop_session already closed the
    // opening, so a defensive close after logout is a
    // harmless no-op success instead of a refusal. Not a
    // clock call: it never moves the app's clock floor,
    // and it emits no app event (the dispatch's own
    // kTargetClosed carries the disarm).
    bool close_keyboard();

    // Clear the chat search (M14.3): clear the M10.5 filter
    // on the wired chat panel and, when the keyboard is open
    // for a search, close the M13.6 opening too, so the
    // in-VR clear path is one app call and a search draft
    // never survives its own clear. A clear while the
    // keyboard is open for a chat draft leaves the keyboard
    // alone (the draft is still being typed). The panel does
    // not need to be open or registered with the panel
    // manager — the mirror window clears a hidden panel the
    // same way. Refuses on an invalid app, with no chat
    // panel wired, with no session running, or when the
    // panel's clear refuses (no filter attached, or an
    // invalid filter) — the keyboard opening untouched,
    // last_error from the panel. A close refusal after a
    // good clear is unreachable for a valid app (close
    // refuses only an invalid app or neither a keyboard
    // nor a dispatch wired, and a search target implies a
    // dispatch is wired); the branch is defensive. Not a
    // clock call: it never moves the app's clock floor,
    // and it emits no app event (the panel's own
    // kSearchCleared and the dispatch's kTargetClosed
    // carry the clear).
    bool clear_chat_search();

    // Mute / unmute the mic (M14.4): the app owns the
    // M10.2 mic — the mute the wearer chose, as an app
    // call, so the mirror window and the in-VR mic
    // control never drive the mic by hand. The mic's own
    // events are forwarded as the app's (kMicMuted /
    // kMicUnmuted, then kMicTalkStopped / kMicTalkStarted
    // when the live state flips), in the mic's own order.
    // A no-op (muting an already-muted mic) is a success
    // with no events. Refuses on an invalid app, or with
    // no mic wired — the mic untouched, last_error set.
    // Does NOT require a session running: the mic is
    // process state, not session state (see the file
    // comment), so the wearer mutes before login and the
    // mute survives logout. Not a clock call: it never
    // moves the app's clock floor.
    bool set_mic_muted(bool muted);
    // Toggle the mic's mute (M14.4): the same call as
    // set_mic_muted(!is_muted()), with the same refusals
    // and the same forwarded events.
    bool toggle_mic_muted();

    // Switch the mic's mode (M14.4): open mic or
    // push-to-talk, as an app call. The mic's own events
    // are forwarded as the app's (kMicModeChanged, then
    // kMicTalkStarted / kMicTalkStopped when the live
    // state flips). A switch clears the talk hold, so a
    // held button never leaks into the new mode. Setting
    // the current mode is a no-op success with no events.
    // Refuses on an invalid app, with no mic wired, or
    // on an invalid mode — the mic untouched, last_error
    // from the mic. Does NOT require a session running,
    // and is not a clock call, like set_mic_muted.
    bool set_mic_mode(MicMode mode);

    // Feed the talk button's live state (M14.4): the
    // frame loop reads the Touch talk button each frame
    // and feeds it here, so push-to-talk transmits while
    // the button is held and only while it is held. The
    // mic's own events are forwarded as the app's
    // (kMicTalkStarted / kMicTalkStopped when the live
    // state flips). Repeated calls with the same value
    // are no-op successes with no events, and feeding a
    // hold in open mode records nothing — the mic is
    // already live there. Refuses only on an invalid app
    // or with no mic wired. Does NOT require a session
    // running, and is not a clock call, like
    // set_mic_muted — the feed rides the frame loop's
    // tick, which already validates the clock.
    bool set_mic_talk_held(bool held);

    // Set the chat scope (M14.5): the scope the next
    // message goes to, as an app call, so the scope
    // panel's rows and the mirror window never drive the
    // selector by hand. Whisper keeps a listed stored
    // target, otherwise picks the nearest avatar when
    // one is nearby (an empty roster leaves no target —
    // ready_to_send() reads false until one is picked);
    // Nearby / Shout clear the target. The change may
    // move the target as well as the scope, so the app
    // emits one kChatScopeChanged carrying the scope +
    // target after the call; a set that changes nothing
    // (the current scope, with the same target the
    // re-pick would keep) is a no-op success with no
    // event. Refuses on an invalid app, with no scope
    // selector wired, with no session running, or on an
    // out-of-range scope — the selector untouched,
    // last_error set. Requires a session: the scope is
    // chosen in-world, on the panel the session
    // registers. Not a clock call: it never moves the
    // app's clock floor.
    bool set_chat_scope(ChatScope scope);
    // Set the whisper target (M14.5): pick the avatar
    // the next Whisper goes to, as an app call — the
    // scope becomes Whisper. The app emits one
    // kChatScopeTargetChanged carrying the scope +
    // target after the call; setting the target already
    // picked is a no-op success with no event. Refuses
    // on an invalid app, with no scope selector wired,
    // with no session running, or on an empty id / an id
    // not listed in the roster — the selector untouched,
    // last_error from the selector. Requires a session
    // and is not a clock call, like set_chat_scope.
    bool set_chat_whisper_target(const std::string& agent_id);

    // Play a gesture (M14.6): start the M9.4 gesture at
    // now_s, as an app call — the picker panel's rows
    // still start the player directly on a click, and
    // this is the same start for the mirror window and
    // any non-panel trigger (a Touch shortcut that plays
    // a gesture without opening the picker). The player's
    // own events are forwarded as the app's (a play that
    // replaces a playing gesture forwards kGestureStopped
    // for the old one first, then kGestureStarted for
    // the new one), in the player's own order. Refuses on
    // an invalid app, with no gesture player wired, with
    // no session running, or when the player refuses
    // (an invalid kind, or a backwards clock — reachable
    // when the picker panel drove the player past the app
    // clock by hand) — the player untouched, last_error
    // from the player. Requires a session: a gesture is
    // the avatar doing something in-world. A clock call:
    // it takes a now_s, refuses a non-finite or backwards
    // clock, and moves the app's clock floor on success.
    // Since M17.4 it counts the gesture in the session
    // summary itself (the watch's call-time half) — the
    // caller stops noting the play with note_gesture()
    // afterwards, and the tick's watch half notes the
    // starts a picker-panel click drove directly (see
    // xr_session_summary.h).
    bool play_gesture(GestureKind kind, double now_s);
    // Stop the playing gesture (M14.6): the same call as
    // the picker's Stop row, as an app call — for the
    // mirror window and any non-panel trigger. The
    // player's kStopped is forwarded as the app's
    // kGestureStopped. Refuses on an invalid app, with
    // no gesture player wired, with no session running,
    // or when the player refuses (nothing playing, or a
    // backwards clock) — the player untouched, last_error
    // from the player. Requires a session and is a clock
    // call, like play_gesture.
    bool stop_gesture(double now_s);

    // Record a local keystroke (M15.1): feed the wired
    // keyboard's draft state into the wired M9.5 typing
    // indicator, as an app call — the frame loop (or the
    // Win32 leg) calls this after every keyboard press
    // and after a submit / dismiss, so the wearer's own
    // typing line follows the draft without the leg
    // driving the indicator by hand. The indicator's
    // note_local_keystroke reads the keyboard's draft
    // itself: a non-empty draft counts as typing while
    // the last keystroke is recent, an empty draft (a
    // submit, a dismiss, a backspace to empty) clears
    // typing at once. Local typing changes emit no app
    // event — the indicator emits none for local typing,
    // the keyboard already reports the keystrokes — so
    // this is a note_* call: it never clears events()
    // and never moves them. Refuses on an invalid app,
    // with no typing indicator or no keyboard wired,
    // with no session running, or when the indicator
    // refuses (a backwards clock — reachable only when
    // something drove the indicator past the app clock
    // by hand) — the indicator untouched, last_error
    // from the indicator. Requires a session: the
    // keyboard only opens in-world (M13.6), so there is
    // no draft to read before login. A clock call: it
    // takes a now_s, refuses a non-finite or backwards
    // clock, and moves the app's clock floor on success,
    // the way play_gesture does.
    bool note_local_keystroke(double now_s);
    // Mark one avatar typing (M15.1): the remote half of
    // the M9.5 indicator, as an app call — the feed the
    // core's typing reports will drive when the lp_*
    // typing surface lands (there is none yet, so the
    // leg feeds this from the roster's own reports for
    // now, and the shell invents no typing protocol).
    // A new typer is forwarded as the app's own
    // kTypingStarted, carrying the id and the time; a
    // refresh of a typer already live emits nothing and
    // is a success with no event. Refuses on an invalid
    // app, with no typing indicator wired, with no
    // session running, or when the indicator refuses (an
    // invalid id / name, a new id past the cap, or a
    // backwards clock) — the indicator untouched,
    // last_error from the indicator. Requires a session:
    // a remote typer is an avatar in-world. A clock
    // call, like note_local_keystroke.
    bool set_remote_typing(const std::string& agent_id,
                           const std::string& display_name, double now_s);
    // Clear one avatar's typing record (M15.1): the app
    // calls this on the roster's kAvatarLeft event, so a
    // typer who left never reads as typing until the
    // timeout. The indicator's kTypingStopped is
    // forwarded as the app's own kTypingStopped. Clearing
    // an id that is not typing is a no-op success with no
    // event — that is a normal state, not an error, the
    // way the indicator itself treats it. Refuses on an
    // invalid app, with no typing indicator wired, with
    // no session running, or when the indicator refuses
    // (a backwards clock) — the indicator untouched,
    // last_error from the indicator. Requires a session
    // and is a clock call, like set_remote_typing.
    bool clear_remote_typing(const std::string& agent_id, double now_s);

    // True while the wearer is typing at now_s (M15.1):
    // a keystroke was recorded, the draft was non-empty
    // at that keystroke, and now_s - last keystroke is
    // within the idle time. False while idle or when no
    // typing indicator is wired. A read-only call: it
    // never requires a session running, and it never
    // sets an error.
    bool local_typing(double now_s) const {
        return typing_ != nullptr && typing_->local_typing(now_s);
    }
    // True while the avatar is typing at now_s (M15.1)
    // — live: past the timeout reads false even before
    // the next tick's prune. False with no indicator
    // wired. A read-only call.
    bool is_typing(const std::string& agent_id, double now_s) const {
        return typing_ != nullptr && typing_->is_typing(agent_id, now_s);
    }
    // How many remote typers are live at now_s (M15.1).
    // 0 with no indicator wired. A read-only call.
    std::size_t remote_typing_count(double now_s) const {
        return typing_ != nullptr ? typing_->remote_count(now_s) : 0;
    }
    // Agent ids of the live remote typers at now_s
    // (M15.1), in first-reported order. Empty with no
    // indicator wired. A read-only call.
    std::vector<std::string> typing_ids(double now_s) const {
        return typing_ != nullptr ? typing_->typing_ids(now_s)
                                  : std::vector<std::string>();
    }
    // The typing line at now_s (M15.1): "" when nobody
    // is typing, "You are typing…" for the wearer alone,
    // "Alice is typing…" for one remote typer, "You and
    // Alice are typing…" / "Alice and Bob are typing…"
    // for two, "Alice, Bob and 1 other are typing…" for
    // three or more. "" with no indicator wired. A
    // read-only call — the mirror window and the
    // in-headset readout print it without a session.
    std::string typing_line(double now_s) const {
        return typing_ != nullptr ? typing_->typing_line(now_s) : "";
    }

    // Show or hide every name tag (M15.2): the app owns
    // the M10.7 options through the wired M11.2 store, so
    // the settings panel's name-tag rows and the mirror
    // window never drive the options by hand. The store's
    // own event is forwarded as the app's
    // kNameTagSettingChanged ("show_tags", 0 / 1). A set
    // of the value already held still emits — the options
    // emit on every successful set, and the app forwards
    // what they emit. Refuses on an invalid app, with no
    // name-tag store wired, or when the store refuses —
    // the options untouched, last_error from the store.
    // Does NOT require a session running: the options are
    // process state, not session state (see the file
    // comment), so the wearer hides the tags before login
    // and the choice survives logout. Not a clock call:
    // it never moves the app's clock floor.
    bool set_nametag_show_tags(bool show);
    // Set the tag cutoff in metres (M15.2), in (0, 1000].
    // The store's event is forwarded as the app's
    // kNameTagSettingChanged ("max_distance_m", the plain
    // value). Refuses on an invalid app, with no store
    // wired, or on an out-of-range / non-finite distance
    // — the options untouched, the file unwritten,
    // last_error from the store. Does NOT require a
    // session running, and is not a clock call, like
    // set_nametag_show_tags.
    bool set_nametag_max_distance_m(double distance_m);
    // Turn the speaking highlight on or off (M15.2). The
    // store's event is forwarded as the app's
    // kNameTagSettingChanged ("speaking_highlight", 0 / 1).
    // Refuses on an invalid app or with no store wired —
    // the options untouched, last_error set. Does NOT
    // require a session running, and is not a clock call,
    // like set_nametag_show_tags.
    bool set_nametag_speaking_highlight(bool highlight);
    // Restore every name-tag option to its default (M15.2)
    // and persist that. The store's event is forwarded as
    // the app's kNameTagReset (an empty setting, value 0).
    // Refuses on an invalid app or with no store wired —
    // the options untouched, last_error set. Does NOT
    // require a session running, and is not a clock call,
    // like set_nametag_show_tags.
    bool reset_nametag_options();

    // Whether name tags are shown (M15.2), read live from
    // the wired store — true when no store is wired (the
    // default: nothing recorded, so nothing hidden). A
    // read-only call: it never requires a session running.
    bool nametag_show_tags() const {
        return nametag_store_ != nullptr
                   ? nametag_store_->options().values().show_tags
                   : true;
    }
    // The tag cutoff in metres (M15.2), read live from the
    // wired store — 32.0 when no store is wired. A
    // read-only call.
    double nametag_max_distance_m() const {
        return nametag_store_ != nullptr
                   ? nametag_store_->options().values().max_distance_m
                   : 32.0;
    }
    // Whether the speaking highlight is on (M15.2), read
    // live from the wired store — true when no store is
    // wired. A read-only call.
    bool nametag_speaking_highlight() const {
        return nametag_store_ != nullptr
                   ? nametag_store_->options().values().speaking_highlight
                   : true;
    }
    // True when every name-tag option is at its default
    // (M15.2) — true when no store is wired. A read-only
    // call.
    bool nametag_is_default() const {
        return nametag_store_ != nullptr
                   ? nametag_store_->options().is_default()
                   : true;
    }
    // The tag state for one avatar (M15.2): the visible /
    // highlighted decision from the roster + the head pose
    // under the wired options — the read the Filament leg
    // calls once per avatar per frame, on the M10.7
    // contract (visible is show_tags AND the roster's tag
    // visibility at this cutoff; highlighted is visible
    // AND speaking_highlight AND the avatar speaking).
    // Refuses a null `out`, an unknown agent id, or bad
    // head args — leaving *out untouched and setting
    // last_error from the options — and with no store
    // wired, last_error set from the app. Does NOT require
    // a session running: the tags are read before login
    // and after logout. A read-only call: it never moves
    // the app's clock floor.
    bool nametag_tag_state_for(const SocialRoster& roster,
                               const std::string& agent_id,
                               const double head_position[3],
                               const double head_orientation[4],
                               NameTagState* out) const;

    // Use a canned phrase (M15.3): apply the phrase at
    // `row` (0..phrase_row_count()-1 — the eight fixed
    // phrases, then the custom phrases in store order
    // when a store is wired) the way a click on that row
    // would — the phrase drops into the M6 keyboard draft,
    // or posts straight to the M4 chat log as a local echo,
    // whichever target the panel holds — so the mirror
    // window's quick replies and any Touch shortcut use a
    // phrase without driving the panel by hand. The
    // panel's own events are forwarded as the app's
    // (kCannedPhraseInserted / kCannedPhraseSent,
    // carrying the phrase and the time it happened at).
    // The Close row (the last row) is not a phrase: it
    // refuses here (the panel closes through the panel
    // manager, not through a phrase call), the same way a
    // row outside the table refuses. Refuses on an invalid
    // app, with no canned phrases panel wired, with no
    // session running, or when the panel refuses (a hidden
    // panel, a target with no destination, a phrase the
    // keyboard refuses past the draft cap, or a post the
    // log refuses) — the draft and the log untouched,
    // last_error from the panel. Requires a session: a
    // phrase is the wearer speaking in-world. A clock
    // call: it takes a now_s, refuses a non-finite or
    // backwards clock, and moves the app's clock floor on
    // success, the way play_gesture does.
    bool use_canned_phrase(int row, double now_s);
    // Add a custom phrase as an app call (M16.3): through
    // the panel's store, so the phrase is persisted
    // write-through and the panel grows by one row. The app
    // emits one kCustomPhraseAdded carrying the phrase and
    // the new phrase's custom index. Refuses on an invalid
    // app, with no canned phrases panel wired, with no
    // store wired to the panel, or when the panel refuses
    // (empty, too long, a newline, a duplicate of a fixed
    // or a custom phrase, or the list full) — the list
    // untouched, last_error from the panel. Does NOT
    // require a session running: the phrase list is a
    // preference that survives logout, the way the
    // name-tag options do. Not a clock call: it never
    // moves the app's clock floor.
    bool add_custom_phrase(const std::string& text);
    // Rename a custom phrase by its custom index
    // (0..custom_phrase_count()-1) as an app call
    // (M16.3): through the panel's store, persisted
    // write-through. The app emits one
    // kCustomPhraseRenamed carrying the new phrase and
    // the index. Refuses on an invalid app, with no panel
    // or store wired, a bad index, or a new text the add
    // would refuse — the list untouched, last_error from
    // the panel. Renaming to the text already held is a
    // no-op success with no event, the way a scope set
    // that changes nothing is. Does NOT require a session
    // running, and is not a clock call.
    bool rename_custom_phrase(int index, const std::string& text);
    // Remove a custom phrase by its custom index as an app
    // call (M16.3): through the panel's store, persisted
    // write-through, and the panel shrinks by one row. The
    // app emits one kCustomPhraseRemoved carrying the
    // removed phrase and the index. Refuses on an invalid
    // app, with no panel or store wired, or a bad index —
    // the list untouched, last_error from the panel. Does
    // NOT require a session running, and is not a clock
    // call.
    bool remove_custom_phrase(int index);
    // The custom phrases the wired panel holds (M16.3):
    // the store's list, or empty when no panel is wired
    // or the panel has no store. A read-only call: it
    // never requires a session running.
    std::vector<std::string> custom_phrases() const {
        if (phrases_ == nullptr || phrases_->custom_store() == nullptr) {
            return {};
        }
        return phrases_->custom_store()->phrases();
    }
    // Switch the phrase target (M15.3): the draft or the
    // direct send, as an app call — the target the next
    // use_canned_phrase goes to. The app emits one
    // kCannedPhraseTargetChanged carrying the target
    // after the call (the panel emits nothing on a
    // switch); switching to the target already held is a
    // no-op success with no event. Switching never moves
    // text: a half-typed draft stays in the keyboard, a
    // sent phrase stays in the log. Refuses on an invalid
    // app, with no canned phrases panel wired, or on an
    // invalid target — the target untouched, last_error
    // from the panel. Does NOT require a session running:
    // the target is a preference that survives logout,
    // the way the name-tag options do. Not a clock call:
    // it never moves the app's clock floor.
    bool set_canned_phrase_target(PhraseTarget target);

    // The phrase target the next use goes to (M15.3):
    // the panel's target, kDraft when no panel is wired.
    // A read-only call: it never requires a session
    // running.
    PhraseTarget canned_phrase_target() const {
        return phrases_ != nullptr ? phrases_->target()
                                   : PhraseTarget::kDraft;
    }
    // One line for the mirror window (M15.3): the panel's
    // own summary line ("Canned phrases: 8 phrases (to
    // draft)" / "(direct send)"), or "" when no panel is
    // wired. A read-only call.
    std::string canned_phrases_summary_line() const {
        return phrases_ != nullptr ? phrases_->summary_line() : "";
    }

    // Unmute one avatar by id (M15.4): the app owns the
    // M9.3 mute panel — the mute list the mirror window
    // shows and any Touch shortcut unmute through here,
    // instead of driving the panel by hand. The panel's
    // own event is forwarded as the app's
    // kMutePanelUnmuted, carrying the id and the name
    // shown on the row (the display name when listed, the
    // id when they left). The unmute is a direct action
    // on the panel, not a row click: it works whether or
    // not the panel is visible, and it covers an avatar
    // past the display cap, who has no row to click. The
    // panel's rows still unmute directly on a click, the
    // way the gesture picker's rows still start the
    // player. Refuses on an invalid app, with no mute
    // panel wired, or when the panel refuses (an empty id,
    // or an avatar who is not muted) — the roster
    // untouched, last_error from the panel. Does NOT
    // require a session running: the mute set is local
    // state that survives a drop and a reconnect, the way
    // the mic's mute does. Not a clock call: it never
    // moves the app's clock floor.
    bool unmute_avatar(const std::string& agent_id);
    // Unmute the whole mute set (M15.4): one app call for
    // the mirror window's Unmute-all row and any Touch
    // shortcut, instead of driving the panel by hand. The
    // panel's own event is forwarded as the app's
    // kMutePanelUnmutedAll, carrying the count of avatars
    // unmuted (the whole set, including avatars past the
    // display cap). Refuses on an invalid app, with no
    // mute panel wired, or when the panel refuses (an
    // empty mute set) — the roster untouched, last_error
    // from the panel. Does NOT require a session running,
    // and is not a clock call, like unmute_avatar. A stop
    // never touches the panel: the mute set survives
    // logout, and the next session starts with the same
    // mutes.
    bool unmute_all();

    // Toggle the details subject's local mute (M17.6):
    // the app owns the M9.2 details panel's mute row —
    // the panel the friends click opens (M13.2) — so a
    // Touch shortcut or the mirror window toggles
    // through here instead of driving the panel by
    // hand. The panel's own event is forwarded as the
    // app's kAvatarMuted / kAvatarUnmuted, carrying the
    // subject id + name. A direct action, not a row
    // click: it works whether or not the panel is
    // visible, and after the subject left (pre-muting
    // an absent id sticks). Muting a speaking avatar
    // stops its speaking (the roster rule). Refuses on
    // an invalid app, with no details panel wired, or
    // with no subject open — the roster untouched,
    // last_error set. Does NOT require a session
    // running and is not a clock call, like
    // unmute_avatar.
    bool toggle_mute();
    // Mute the details subject by id (M17.6): the
    // mute-direction half the M15.4 unmutes lacked.
    // Refuses when agent_id is not the details subject
    // (the toggle is the focused avatar's, the way the
    // friends label shows it) or the subject is already
    // muted — the roster untouched, last_error set.
    // Otherwise toggle_mute()'s rules: forwarded as
    // kAvatarMuted, no session required, not a clock
    // call.
    bool mute_avatar(const std::string& agent_id);

    // One line for the mirror window (M15.4): the panel's
    // own summary line ("Muted: Ada, Bo (2)" / "Muted:
    // none"), or "" when no panel is wired. A read-only
    // call.
    std::string mute_summary_line() const {
        return mute_ != nullptr ? mute_->summary_line() : "";
    }

    // Feed the wearer's mic level (M15.5): the app owns the
    // M9.7 voice level meter — the frame loop feeds the
    // measured level once per frame here instead of driving
    // the meter by hand, so the mirror window and the
    // in-headset readout read one voice_level_lines() from
    // the app. The meter emits no events, so this emits
    // none either — a successful feed clears events() and
    // pushes nothing. Refuses on an invalid app, with no
    // meter wired, or when the meter refuses (a level
    // outside [0, 1], a non-finite level, or a backwards
    // clock — reachable when something drove the meter
    // past the app clock by hand) — the meter untouched,
    // last_error from the meter. Does NOT require a session
    // running: the mic is process state, not session state,
    // the way the mic's mute and talk feed are, so the
    // frame loop feeds from launch and the wearer speaks
    // before login. A clock call: it takes a now_s, refuses
    // a non-finite or backwards clock, and moves the app's
    // clock floor on success, the way play_gesture does.
    // A stop never touches the meter: the local level goes
    // quiet by its own timeout and the remote levels go
    // stale by the roster's own windows. The app never
    // invents a level: the feed carries the mic's measured
    // level, and a missing feed reads as silence.
    bool feed_local_voice_level(double level, double now_s);

    // The wearer's mic level at now_s (M15.5), or -1.0 when
    // no meter is wired, no level was ever fed, or the last
    // feed is older than the meter's local timeout (the
    // boundary inclusive — exactly at the timeout the level
    // still lives). A read-only call: it never requires a
    // session running, and it never sets an error.
    double local_voice_level(double now_s) const {
        return meter_ != nullptr ? meter_->local_level(now_s) : -1.0;
    }
    // One avatar's live level at now_s (M15.5), or -1.0 when
    // no meter is wired, the id is not in the roster, the
    // avatar is muted, or its level is stale. A read-only
    // call.
    double voice_level_of(const std::string& agent_id,
                          double now_s) const {
        return meter_ != nullptr ? meter_->level_of(agent_id, now_s)
                                 : -1.0;
    }
    // How many live levels there are at now_s (M15.5) —
    // remote avatars plus the wearer when live. 0 with no
    // meter wired. A read-only call.
    std::size_t voice_level_count(double now_s) const {
        return meter_ != nullptr ? meter_->count(now_s) : 0;
    }
    // The readout lines at now_s (M15.5): one line per live
    // level, loudest first, ties by display name ("You" for
    // the wearer) — the lines the mirror window and the
    // in-headset readout draw. Empty with no meter wired or
    // nothing live. A read-only call.
    std::vector<std::string> voice_level_lines(double now_s) const {
        return meter_ != nullptr ? meter_->level_lines(now_s)
                                 : std::vector<std::string>();
    }
    // The one-line headline at now_s (M15.5): "Loudest:
    // Alice (0.80)" — "You" when the wearer is loudest —
    // or "" when nothing is live or no meter is wired. A
    // read-only call.
    std::string loudest_voice_line(double now_s) const {
        return meter_ != nullptr ? meter_->loudest_line(now_s) : "";
    }

    // Set the diagnostics auto-send toggle (M15.6): the
    // app owns the M1 toggle — one call moves both halves:
    // the persisted choice (the wired DiagnosticsPrefs,
    // write-through on every change, so the choice
    // survives a relaunch) and the live reporter flag
    // (the wired DiagnosticsReporter, so the reporter
    // and the mirror window's checkbox agree in the same
    // call instead of at the next launch). The prefs'
    // setter never refuses — a failed write keeps the
    // in-memory state — and the reporter's setter never
    // refuses either, so this refuses only on an invalid
    // app or with no prefs wired. With prefs wired but
    // no reporter, the choice still persists and the leg
    // applies it at the next launch; with a reporter
    // wired but no prefs, the call refuses — the prefs
    // is the toggle's home, and a reporter-only set
    // would silently stop persisting. Neither half emits
    // events, so this emits none either — a successful
    // set clears events() and pushes nothing. Does NOT
    // require a session running: the toggle is process
    // state, not session state, the way the mic's mute
    // is, so the wearer toggles before login and the
    // choice survives logout. Not a clock call: neither
    // half keeps time, so it takes no now_s and never
    // moves the app's clock floor. A stop never touches
    // it.
    bool set_diagnostics_auto_send(bool enabled);

    // The auto-send toggle now (M15.6): the persisted
    // choice when prefs are wired — the authority, so a
    // reporter driven by hand never overrides it — the
    // reporter's live flag when only a reporter is wired,
    // true (the default ON, Joe's order) when neither is
    // wired. A read-only call: it never requires a
    // session running, and it never sets an error.
    bool diagnostics_auto_send() const {
        if (diag_prefs_ != nullptr) return diag_prefs_->auto_send();
        if (diag_reporter_ != nullptr) return diag_reporter_->enabled();
        return true;
    }

    // The scope the next message goes to (M14.5), read
    // live from the wired selector — kNearby when no
    // selector is wired. A read-only call: it never
    // requires a session running.
    ChatScope chat_scope() const {
        return scope_ != nullptr ? scope_->scope() : ChatScope::kNearby;
    }
    // The whisper target id (M14.5), "" with no target
    // or no selector wired. A read-only call.
    std::string chat_scope_target_id() const {
        return scope_ != nullptr ? scope_->whisper_target_id() : "";
    }
    // The whisper target name (M14.5), "" with no target
    // or no selector wired — the stored name even after
    // the target left. A read-only call.
    std::string chat_scope_target_name() const {
        return scope_ != nullptr ? scope_->whisper_target_name() : "";
    }
    // True when a message can be sent with the current
    // scope (M14.5): always true for Nearby / Shout,
    // true for Whisper only when the target is listed in
    // the roster right now. False with no selector wired.
    // A read-only call.
    bool chat_scope_ready_to_send() const {
        return scope_ != nullptr && scope_->ready_to_send();
    }

    // The gesture playing now (M14.6), or kInvalid when
    // idle or when no gesture player is wired. A
    // read-only call: it never requires a session running.
    GestureKind current_gesture() const {
        return player_ != nullptr ? player_->current_kind()
                                  : GestureKind::kInvalid;
    }
    // True while a gesture is playing (M14.6). False
    // while idle or when no gesture player is wired. A
    // read-only call.
    bool gesture_is_playing() const {
        return player_ != nullptr && player_->is_playing();
    }

    // The session summary block at now_s, read live from
    // the wired summary — the five lines in order (see
    // xr_session_summary.h), the time read live from the
    // play-time clock. "" when no summary is wired or the
    // block refuses the clock (last_error set from the
    // summary's own error). A read-only call: it never
    // moves the app's clock floor, and it never moves the
    // stopped summary block.
    std::string summary_block(double now_s) const;

    // The block snapshotted at the last successful stop
    // (M13.1) — what the mirror window prints at logout,
    // so the post-logout block is the session that just
    // ended, not a live read after the clock stopped.
    // "" before any stop, while no summary is wired, or
    // after the next session starts (start_session clears
    // it). A read-only call.
    const std::string& stopped_summary_block() const {
        return stopped_summary_block_;
    }

    // The now_s the stopped block was snapshotted at, or
    // -1 before any stop, while no summary is wired, or
    // after the next session starts. A read-only call.
    double summary_block_time_s() const {
        return stopped_summary_time_s_;
    }

    // The subsystems this app drives (non-owning; null
    // where unwired).
    PlayTimeSession* play_time() const { return play_time_; }
    IdleTracker* idle() const { return idle_; }
    SessionResumer* resumer() const { return resumer_; }
    PanelManager* panels() const { return panels_; }
    MirrorStatus* status() const { return status_; }
    SessionSummary* summary() const { return summary_; }
    AvatarDetailsPanel* details() const { return details_; }
    OnboardingGate* gate() const { return gate_; }
    ChatToastNotifier* notifier() const { return notifier_; }
    VrKeyboard* keyboard() const { return keyboard_; }
    KeyboardDispatch* dispatch() const { return dispatch_; }
    MicState* mic() const { return mic_; }
    // The wired chat scope selector (M14.5) — the
    // trailing argument when one was given, otherwise the
    // selector from VrAppPanels (the panel the session
    // registers); null when neither is wired. The Win32
    // leg reads summary_line() through it. A read-only
    // call.
    ChatScopeSelector* scope() const { return scope_; }
    // The wired gesture player (M14.6) — the trailing
    // argument when one was given, otherwise the player
    // behind the picker panel in VrAppPanels (the panel
    // the session registers); null when neither is wired.
    // The Win32 leg reads summary_line() through it. A
    // read-only call.
    GesturePlayer* gesture_player() const { return player_; }
    // The wired typing indicator (M15.1) — the trailing
    // argument when one was given; null when none is
    // wired. The Win32 leg reads typing_line() through
    // the app, not through this pointer. A read-only
    // call.
    TypingIndicator* typing() const { return typing_; }
    // The wired name-tag options store (M15.2) — the
    // trailing argument when one was given; null when
    // none is wired. The store owns the options the app
    // drives, and it is the store the leg constructs at
    // startup so the wearer's last choices load. The
    // Win32 leg reads the values through the app, not
    // through this pointer. A read-only call.
    NameTagOptionsStore* nametag_store() const {
        return nametag_store_;
    }
    // The wired canned phrases panel (M15.3) — the
    // trailing argument when one was given, otherwise the
    // panel from VrAppPanels (the panel the session
    // registers); null when neither is wired. The Win32
    // leg reads the summary line through the app, not
    // through this pointer. A read-only call.
    CannedPhrasesPanel* canned_phrases() const { return phrases_; }
    // The wired mute panel (M15.4) — the trailing
    // argument when one was given, otherwise the panel
    // from VrAppPanels (the panel the session registers);
    // null when neither is wired. The Win32 leg reads the
    // summary line through the app, not through this
    // pointer. A read-only call.
    MutePanel* mute_panel() const { return mute_; }
    // The wired voice level meter (M15.5) — the trailing
    // argument when one was given; null when none is
    // wired. The Win32 leg reads the lines through the
    // app, not through this pointer. A read-only call.
    VoiceLevelMeter* voice_meter() const { return meter_; }
    // The wired diagnostics prefs (M15.6) — the trailing
    // argument when one was given; null when none is
    // wired. The Win32 leg reads the toggle through the
    // app, not through this pointer. A read-only call.
    DiagnosticsPrefs* diagnostics_prefs() const { return diag_prefs_; }
    // The wired diagnostics reporter (M15.6) — the
    // trailing argument when one was given; null when
    // none is wired. The Win32 leg reads the live flag
    // through the app, not through this pointer. A
    // read-only call.
    DiagnosticsReporter* diagnostics_reporter() const {
        return diag_reporter_;
    }
    // The wired mic state store (M16.1) — the trailing
    // argument when one was given; null when none is
    // wired. The Win32 leg reads the persisted mute +
    // mode through the app, not through this pointer. A
    // read-only call.
    MicStateStore* mic_state_store() const { return mic_store_; }
    // The wired social roster (M16.6) — the trailing
    // argument when one was given, otherwise the roster
    // behind the first wired panel that holds one (the
    // friends panel's, then the mute panel's, then the
    // scope selector's, then the avatar details
    // panel's); null when none is wired. The Win32 leg
    // reads the roster's events() through this pointer
    // after tick(), for the kAvatarLeft transitions the
    // prune produced. A read-only call.
    SocialRoster* roster() const { return roster_; }
    AvatarRig* rig() const { return rig_; }
    NearbyRadar* radar() const { return radar_; }

    // The armed keyboard submit target (M13.6): kChat while
    // the keyboard is open for a draft, kSearch while it is
    // open for a query, kNone while no opening is armed (or
    // no dispatch is wired). The Filament leg reads this to
    // decide whether to draw the keyboard panel, and which
    // purpose to label it with. A read-only call.
    KeyboardSubmitTarget keyboard_target() const {
        return dispatch_ != nullptr ? dispatch_->target()
                                    : KeyboardSubmitTarget::kNone;
    }

    // True while a keyboard opening is armed (M13.6) — the
    // keyboard is shown. False while no opening is armed
    // or no dispatch is wired. A read-only call.
    bool keyboard_is_open() const {
        return dispatch_ != nullptr && dispatch_->is_open();
    }

    // The notifier's missed-messages latch (M13.5): true
    // once a poll has observed that messages were dropped
    // from the chat log before the notifier saw them (cap
    // / retention prune / clear between polls), latched
    // until the notifier's resync() clears it. False
    // while no notifier is wired. A read-only call — the
    // mirror window prints it, the app never clears it.
    bool missed_chat_messages() const {
        return notifier_ != nullptr && notifier_->missed_messages();
    }

    // The panels this app registers at session start
    // (M13.3) — the VrAppPanels the caller handed it, as
    // given (null where unwired).
    const VrAppPanels& wired_panels() const { return wired_panels_; }

    // The latest session time any mutating call has seen;
    // the backwards-clock floor for the next call (-1
    // before any call).
    double last_seen_s() const { return last_now_s_; }

    // This call's events, in order — what start_session /
    // stop_session / tick did. A refused call leaves this
    // empty.
    const std::vector<VrAppEvent>& events() const { return events_; }
    const std::string& last_error() const { return last_error_; }

    static const char* event_name(VrAppEventKind kind);

private:
    // Validates now_s against the session clock: finite,
    // >= 0, and not earlier than the last time seen.
    // Sets last_error and returns false on refusal.
    bool valid_now(double now_s) const;

    // The roster the app prunes (M16.6): the trailing
    // argument wins; otherwise the first wired panel
    // that holds one, in VrAppPanels order — the friends
    // panel's roster, then the mute panel's, then the
    // scope selector's (the trailing selector when one
    // was given, else the struct's), then the avatar
    // details panel's (the same way) — so the caller
    // names the roster once, in the panel, and gets both
    // the panel and the prune. A panel with a null roster
    // fills nothing: the search moves on. The meter's
    // roster never fills — it is const, a read-only view
    // — and neither does the radar's, the resumer's, or
    // the status's: none of them is a panel the app
    // registers.
    static SocialRoster* resolve_roster(
        SocialRoster* trailing, const VrAppPanels& wired,
        ChatScopeSelector* scope, AvatarDetailsPanel* details) {
        if (trailing != nullptr) return trailing;
        if (wired.friends != nullptr &&
            wired.friends->roster() != nullptr)
            return wired.friends->roster();
        if (wired.mute != nullptr && wired.mute->roster() != nullptr)
            return wired.mute->roster();
        if (scope != nullptr && scope->roster() != nullptr)
            return scope->roster();
        if (details != nullptr && details->roster() != nullptr)
            return details->roster();
        return nullptr;
    }

    // The rig the app refreshes the radar from (M17.1): the
    // trailing argument wins; otherwise the first wired
    // panel that holds one, in VrAppPanels order — the
    // teleport panel's rig, then the friends panel's, then
    // the region panel's, then the scope selector's (the
    // trailing selector when one was given, else the
    // struct's), then the avatar details panel's (the same
    // way) — so the caller names the rig once, in the
    // panel, and gets both the panel and the radar
    // refresh. A panel with a null rig fills nothing: the
    // search moves on. The radar itself never fills — it
    // is a readout view, not a panel, so the caller hands
    // it as the trailing argument.
    static AvatarRig* resolve_rig(
        AvatarRig* trailing, const VrAppPanels& wired,
        ChatScopeSelector* scope, AvatarDetailsPanel* details) {
        if (trailing != nullptr) return trailing;
        if (wired.teleport != nullptr &&
            wired.teleport->rig() != nullptr)
            return wired.teleport->rig();
        if (wired.friends != nullptr &&
            wired.friends->rig() != nullptr)
            return wired.friends->rig();
        if (wired.region != nullptr && wired.region->rig() != nullptr)
            return wired.region->rig();
        if (scope != nullptr && scope->rig() != nullptr)
            return scope->rig();
        if (details != nullptr && details->rig() != nullptr)
            return details->rig();
        return nullptr;
    }

    // Forward the idle tracker's events from the last
    // call (note_activity / update) into events_, mapping
    // kWentAway / kReturned. No-op when the tracker
    // emitted nothing.
    void forward_idle_events();

    // Forward the chat-toast notifier's events from the
    // last poll into events_, mapping kToastPosted (the
    // toast text carried across). No-op when no notifier
    // is wired or the poll posted nothing.
    void forward_toast_events();

    // Note the newly-seen log lines into the wired
    // session summary (M17.3): one note_message() per
    // line past the chat watch's stamp watermark, sent
    // when from_self, received otherwise. No-op when no
    // summary or no notifier is wired (with no notifier
    // there is no drain for the watch to ride, and the
    // caller notes by hand). A refused note stops the
    // walk at the refused line — the watermark stays
    // behind it, so the next tick retries it — and never
    // fails the frame.
    void note_new_chat_lines();

    // Reset the chat watch's watermark to the log's
    // current end (M17.3): the history the log already
    // holds never counts in the new session, the way the
    // start_session resync never toasts it. No-op when
    // no notifier or log is wired.
    void reset_summary_chat_watch();

    // Note one gesture start into the wired session
    // summary (M17.4) and remember it as the last noted
    // start, so the tick walk below never notes the same
    // start twice. No-op when no summary is wired; a
    // refused note (unreachable for a valid app — the
    // kind was just validated by the player's own start)
    // is ignored and never fails the call that made the
    // play, and the start is not remembered.
    void note_gesture_start(GestureKind kind, double at_s);

    // Note the gesture starts the player made since the
    // last tick into the wired session summary (M17.4):
    // the starts a picker-panel click drove directly,
    // which the app's calls never saw — the walk reads
    // the player's leftover events before tick() clears
    // them, so a panel-driven play counts on the first
    // frame after the click. A start already noted (the
    // app's own play_gesture noted it at call time) is
    // skipped by the remembered (kind, at_s); a stop or
    // finish for the remembered gesture clears it, so a
    // restart of the same kind at the same time after a
    // stop still counts as a new play. No-op when no
    // summary or no player is wired (with no player the
    // caller keeps noting by hand). The watch emits no
    // app event, and a refused note never fails a frame.
    void note_new_gesture_starts();

    // Reset the gesture watch (M17.4): forget the last
    // noted start, so a play in the next session never
    // reads as already noted — the same reset
    // start_session runs for the chat watch and the
    // counters. Also called whenever a stop ends the
    // playing gesture, so a restart of the same kind at
    // the same time counts as a new play: the restart
    // overwrites the stop in the player's events buffer,
    // so the tick walk would never see the stop.
    void reset_summary_gesture_watch();

    // Drain the wired teleport panel's events into the
    // session summary (M17.5): a kTeleported event notes
    // one genuine teleport; kWentBack / kWentForward /
    // kClosed are drained and discarded, never noted.
    // The drain clears the panel buffer (clear_events),
    // so every click counts exactly once — including a
    // repeat teleport to the same landmark, whose event
    // is byte-identical to the last. No-op when no
    // summary or no panel is wired (with no panel the
    // caller keeps noting by hand); with a panel but no
    // summary the buffer is still drained, so a stale
    // click never surfaces in a later session. The watch
    // emits no app event, and a refused note never fails
    // a frame.
    void note_new_teleports();

    // Forward the mic's events from the last mic call
    // into events_, mapping kMuted / kUnmuted /
    // kTalkStarted / kTalkStopped / kModeChanged onto
    // the app's kMicMuted / kMicUnmuted / kMicTalkStarted
    // / kMicTalkStopped / kMicModeChanged, in the mic's
    // own order. No-op when no mic is wired or the call
    // changed nothing.
    void forward_mic_events();

    // Forward the gesture player's events from the last
    // player call into events_, mapping kStarted /
    // kStopped / kFinished onto the app's
    // kGestureStarted / kGestureStopped /
    // kGestureFinished, carrying the gesture and the time
    // it happened at, in the player's own order. No-op
    // when no player is wired or the call changed
    // nothing.
    void forward_gesture_events();

    // Forward the typing indicator's events from the last
    // indicator call into events_, mapping kTypingStarted
    // / kTypingStopped / kTypingExpired onto the app's
    // kTypingStarted / kTypingStopped / kTypingExpired,
    // carrying the avatar id and the time it happened
    // at, in the indicator's own order. No-op when no
    // indicator is wired or the call changed nothing.
    // Local typing changes emit no events, so a local
    // keystroke feed forwards nothing.
    void forward_typing_events();

    // Forward the name-tag options' events from the last
    // store call into events_, mapping kSettingChanged /
    // kReset onto the app's kNameTagSettingChanged /
    // kNameTagReset, carrying the setting name and the new
    // value, in the options' own order. No-op when no
    // store is wired or the call changed nothing.
    void forward_nametag_events();

    // Forward the canned phrases panel's events from the
    // last panel call into events_, mapping
    // kPhraseInserted / kPhraseSent / kClosed onto the
    // app's kCannedPhraseInserted / kCannedPhraseSent /
    // kCannedPhraseClosed, carrying the phrase and the
    // time it happened at, in the panel's own order.
    // No-op when no panel is wired or the call changed
    // nothing.
    void forward_canned_phrase_events();

    // Forward the mute panel's events from the last panel
    // call into events_, mapping kUnmuted / kUnmutedAll
    // onto the app's kMutePanelUnmuted /
    // kMutePanelUnmutedAll, carrying the avatar id and
    // the row name for one unmute and the count for
    // unmute-all, in the panel's own order. No-op when
    // no panel is wired or the call changed nothing.
    void forward_mute_panel_events();

    // Forward the details panel's events from the last
    // app toggle call into events_, mapping kMuted /
    // kUnmuted onto the app's kAvatarMuted /
    // kAvatarUnmuted, carrying the subject id + name.
    // No-op when no details panel is wired. A panel row
    // click's own event is not forwarded — the leg
    // reads the panel directly, the way it reads the
    // friends panel's kFaced before answering it.
    void forward_details_events();

    // Refresh the cached status block from the wired
    // MirrorStatus at now_s (M12.7). No-op when no status
    // is wired; a block refusal keeps the last good block
    // (and its time) rather than blanking the mirror —
    // the refresh never fails a tick, and it never sets
    // last_error (the tick already validated the clock,
    // so a refusal is unreachable in practice).
    void refresh_status_block(double now_s);

    // Register every wired panel from VrAppPanels with
    // the panel manager (M13.3), in PanelId order: the
    // plain set_visible() / visible() panels through
    // register_panel(), chat through
    // register_panel_with_show_hide() so opening it
    // still marks the log read. No-op (true) when no
    // manager is wired. A panel that is not wired is
    // skipped; a panel already registered — by hand, or
    // by an earlier session — is skipped too, so a stop /
    // start registers nothing twice. A registration
    // refusal sets last_error from the manager and
    // returns false (unreachable for a real panel: the
    // manager refuses only an already-registered id,
    // which the skip covers, or a null callback).
    // Registration hides the panel, so nothing is open
    // until the app opens it.
    bool register_panels();

    PlayTimeSession* play_time_ = nullptr;
    IdleTracker* idle_ = nullptr;
    SessionResumer* resumer_ = nullptr;
    PanelManager* panels_ = nullptr;
    MirrorStatus* status_ = nullptr;
    VrAppHooks hooks_;
    SessionSummary* summary_ = nullptr;
    AvatarDetailsPanel* details_ = nullptr;
    VrAppPanels wired_panels_;
    OnboardingGate* gate_ = nullptr;
    ChatToastNotifier* notifier_ = nullptr;
    VrKeyboard* keyboard_ = nullptr;
    KeyboardDispatch* dispatch_ = nullptr;
    MicState* mic_ = nullptr;
    ChatScopeSelector* scope_ = nullptr;
    GesturePlayer* player_ = nullptr;
    TypingIndicator* typing_ = nullptr;
    NameTagOptionsStore* nametag_store_ = nullptr;
    CannedPhrasesPanel* phrases_ = nullptr;
    MutePanel* mute_ = nullptr;
    VoiceLevelMeter* meter_ = nullptr;
    DiagnosticsPrefs* diag_prefs_ = nullptr;
    DiagnosticsReporter* diag_reporter_ = nullptr;
    MicStateStore* mic_store_ = nullptr;
    SocialRoster* roster_ = nullptr;
    AvatarRig* rig_ = nullptr;
    NearbyRadar* radar_ = nullptr;
    bool valid_ = false;
    double last_now_s_ = -1.0;
    // The chat watch's stamp watermark (M17.3): the
    // posted_s of the last log line noted into the
    // session summary (-1 before any line is noted this
    // session), and the lines at that stamp already
    // noted, in arrival order — the same shape as the
    // notifier's own watermark. A cap drop can only
    // remove the oldest of the noted list, so the
    // survivors are always a suffix of it.
    double summary_chat_last_stamp_ = -1.0;
    std::vector<ChatMessage> summary_chat_last_stamp_noted_;
    // The gesture watch's last noted start (M17.4): the
    // kind and the time of the most recent gesture start
    // noted into the session summary (kInvalid / -1 when
    // none is noted this session) — the dedup the tick
    // walk uses, since the player's events() is a
    // single-slot "what this call did" buffer: a start
    // the app's play_gesture already noted at call time
    // is still sitting in the buffer on the next tick,
    // and a stop or finish for it clears this memory.
    GestureKind summary_gesture_last_kind_ = GestureKind::kInvalid;
    double summary_gesture_last_at_s_ = -1.0;
    std::string cached_status_block_;
    double cached_status_time_s_ = -1.0;
    std::string stopped_summary_block_;
    double stopped_summary_time_s_ = -1.0;
    std::vector<VrAppEvent> events_;
    mutable std::string last_error_;
};

}  // namespace lpoculus
