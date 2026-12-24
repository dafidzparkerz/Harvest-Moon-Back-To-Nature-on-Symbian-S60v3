# patches.py: every change to the decompiled source. The copy in ../decomp stays untouched, the changed one goes to build/gsrc
import re
SKIP=set()
P={}                                                # file -> [(old, new[, how often])]; the old text has to be there exactly that often (once)
def p(f,*l):P.setdefault('src/'+f,[]).extend(l)
p('include/cpu_asm.h',('#define SCRATCHPAD_STACK_ENTER()  ','#define SCRATCHPAD_STACK_ENTER() do { } while (0)\n#define OLD_SCRATCHPAD_STACK_ENTER()  '),('#define SCRATCHPAD_STACK_LEAVE()  ','#define SCRATCHPAD_STACK_LEAVE() do { } while (0)\n#define OLD_SCRATCHPAD_STACK_LEAVE()  '),
  ('#define SAVE_RETURN_ADDRESS(where) ','#define SAVE_RETURN_ADDRESS(where) (*(u32 *)(where) = 0)\n#define OLD_SAVE_RETURN_ADDRESS(where) '),
  ('#define pollhost() __asm__ volatile("break 1024")','#define pollhost() hle_wait()'))
# fixed addresses of the console's memory
p('main/main.c',('#define WORK_REGION ((u8 *)0x801BE1B0)','extern u8 g_ram[];\n#define WORK_REGION (g_ram + 0x1BE1B0)'),('(u8 *)0x801F7000','g_ram + 0x1F7000'),('(u8 *)0x801FCFF8','g_ram + 0x1FCFF8'))
p('overlay/11_GF_FARM/people/family.c',('u32 family_tables[5] = {0x80127F98, 0x80127FA4, 0x80127FAC, 0x80127FB8, 0x80127FC4};','extern s16 milestone_group_c_ids[34];\ns16 *family_tables[5] = {milestone_group_c_ids + 4, milestone_group_c_ids + 10, milestone_group_c_ids + 14, milestone_group_c_ids + 20, milestone_group_c_ids + 26};'),('return family_tables[','return (s32)family_tables['))
p('overlay/11_GF_FARM/event/milestones.c',('static s16 milestone_group_c_ids[34]','s16 milestone_group_c_ids[34]'))
# the game stops for good here: at least say why
p('main/graphics/anim.c',('        FntPrint("ANI INIT ERROR \\n");                \\','        extern void hle_log(const char *, ...); hle_log("ANI INIT ERROR %x: %x\\n", (u32)file, file->magic); \\'))
# functions inside functions (GCC only) move out, in front of the one they are in; none of them needs its variables
p('overlay/11_GF_FARM/people/harvest_sprites.c',('harvest_obj_wait_walk(object, HARVEST_NEAR_PROXIMITY);\n        }\n    }\n\n    self = object;','harvest_obj_wait_walk(o, HARVEST_NEAR_PROXIMITY);\n        }\n    }\n\n    self = object;'))
NEST=re.compile(r'(?m)^    (?:s32|void) \w+\([^;{}()]*\)\s*\{\n(?:(?!    \}).*\n)*?    \}\n')
def hoist(t):
    while 1:
        m=NEST.search(t)
        if not m:return t
        f=m.group();t=t[:m.start()]+t[m.end():];i=[x.start() for x in re.finditer(r'(?m)^(?:static |void |s32 |u16 )[^;=\n]*\(',t[:m.start()])][-1]
        t=t[:i]+'static '+re.sub(r'(?m)^    ','',f)+t[i:]
def apply(f,t,used):
    if f in P:
        used.add(f)
        for o,n,*k in P[f]:
            if t.count(o)!=(k[0] if k else 1):raise SystemExit('patch for %s: %d times: %r'%(f,t.count(o),o[:80]))
            t=t.replace(o,n)
    return hoist(t) if f.endswith('.c') else t
def post(u,t):                                      # after the preprocessor
    # the console's processor shifts by the lowest five bits of the amount only (ARM gives 0 from 32 on)
    return ''.join(s if s[:1]=='"' else re.sub(r'(<<|>>)(=?)(\s*)([A-Za-z_]\w*(?:(?:->|\.)\w+|\[[^\[\]]*\]|\([^()]*\))*|\([^()]*[A-Za-z_][^()]*\))',r'\1\2\3((\4) & 31)',s) for s in re.split(r'("(?:[^"\\\n]|\\.)*")',t))
# clang leaves out the first values of an array of length 0
p('main/graphics/anim.h',('    s32 start[0];','    s32 start[];'))
# no "return" written: on the console the result of the last call was still in the register
p('overlay/11_GF_FARM/event/event_request.c',('    scene_claim_entry(event, 1, 0);','    return (struct FarmRequestSlot *)scene_claim_entry(event, 1, 0);'),('    scene_claim_entry(event, 0, 1);','    return (struct FarmRequestSlot *)scene_claim_entry(event, 0, 1);'))
p('overlay/11_GF_FARM/animals/animal_actions.c',('    farm_pick_random_slot(arg);','    return farm_pick_random_slot(arg);'))
p('overlay/11_GF_FARM/menu/shop_dialogues.c',('    shop_item_grant(ITEM_BASKET, 2, 0xD5, SHOP_GRANT_ITEM);','    return shop_item_grant(ITEM_BASKET, 2, 0xD5, SHOP_GRANT_ITEM);'))
p('overlay/10_PdaSamp/pdasamp.c',('    McxGetApl(0, &pda_apl_result);','    return McxGetApl(0, &pda_apl_result);'),('    McxGetTime(0, (unsigned char *)&pda_time_info);','    return McxGetTime(0, (unsigned char *)&pda_time_info);'),('    McxGetSerial(0, &pda_serial_no);','    return McxGetSerial(0, &pda_serial_no);'))
# address 0 could be read (and written) on the console
p('overlay/11_GF_FARM/world/scene.c',('    if (farm_area.mode.data->head.place.value == PLACE_MINE_43)','    if (farm_area.mode.data && farm_area.mode.data->head.place.value == PLACE_MINE_43)'),('    if (farm_area.mode.data->head.place.value == PLACE_MINE)','    if (farm_area.mode.data && farm_area.mode.data->head.place.value == PLACE_MINE)'),
  ('    scene_marked_entries[0]->flags &= ~SCENE_ENTRY_HIDDEN;\n    scene_marked_entries[1]->flags |= SCENE_ENTRY_HIDDEN;\n}','    if (scene_marked_entries[0]) scene_marked_entries[0]->flags &= ~SCENE_ENTRY_HIDDEN;\n    if (scene_marked_entries[1]) scene_marked_entries[1]->flags |= SCENE_ENTRY_HIDDEN;\n}'))
# the save state window, once per picture; address 0 again
p('main/main.c',('        rand_range(65535);\n        pad_vibration_tick();','        { extern void popup_poll(int, int); popup_poll(loading_screen_is_active() == 0 && main_scene != SCENE_SAVE && main_scene != SCENE_LOAD && main_scene != SCENE_MEMCARD && main_scene != SCENE_LIVESTOCK_TRADE && main_scene != SCENE_PDA_SAMPLE,\n            main_scene == SCENE_TITLE ? 0x1000000 : game_state.progress.clock.date.year << 8 | game_state.progress.clock.date.season << 6 | game_state.progress.clock.date.day); }\n        rand_range(65535);\n        pad_vibration_tick();'))
p('overlay/11_GF_FARM/people/player.c',('    result_value = *(s32 *)ground_hit_primitive();','    result_value = ground_hit_primitive() ? *(s32 *)ground_hit_primitive() : 0;'),('    player_status_word = *(u32 *)ground_hit_primitive();','    player_status_word = ground_hit_primitive() ? *(u32 *)ground_hit_primitive() : 0;'))
# no floating point: the lengths are x 65536, the angle is x 2^28 (see hle_sine)
p('overlay/11_GF_FARM/event/event_commands.c',('    double step;\n    double dx;\n    double dz;\n','    extern int hle_sine(long long);\n    long long step;\n    s32 dx;\n    s32 dz;\n'),('step = 0.13089958333333332;','step = 35138089;'),('        dx = 157.0795;\n        dz = 0.0;','        dx = 10294362;\n        dz = 0;'),('        double radius = 1200.0;\n','        s32 radius = 1200;\n'),('        double radius = 157.0;\n','        s32 radius = 157;\n'),
  ('radius * sin(step);','(long long)radius * hle_sine(step) >> 14;'),('radius * cos(step);','(long long)radius * hle_sine(step + 421657428) >> 14;'),('radius * sin(step + 1.570795);','(long long)radius * hle_sine(step + 421657072) >> 14;'),('radius * cos(step + 1.570795);','(long long)radius * hle_sine(step + 421657072 + 421657428) >> 14;'),
  ('pos->vx = x + dx;','pos->vx = (x * 65536 + dx) / 65536;'),('pos->vz = z + dz;','pos->vz = (z * 65536 + dz) / 65536;'),('pos->vx += (s32)dx;','pos->vx += dx / 65536;'),('pos->vz += (s32)dz;','pos->vz += dz / 65536;'),('abs((s32)dx) >= abs((s32)dz)','abs(dx / 65536) >= abs(dz / 65536)'),('(dx < 0.0)','(dx < 0)'),('(dz < 0.0)','(dz < 0)'))
# the handlers write 32 bits
p('overlay/11_GF_FARM/estate.c',('    u8 callback_value;\n    s32 callback_result;','    s32 callback_value;\n    s32 callback_result;'),('[callback_result], callback_value, 0,','[callback_result], (u8)callback_value, 0,'))
# the arrays behind the header belong to it too: the compiler must not know the length
p('overlay/15_saveload/saveload.c',('static u8 save_file_header[0x80];','static u8 save_file_header[0x80];\nstatic inline u8 *sfh(void) { u8 *q = save_file_header; __asm__("" : "+r"(q)); return q; }\n#define save_file_header (sfh())'))
# no argument written: on the console it was still in the register
p('overlay/11_GF_FARM/people/harvest_sprites.c',('        action();\n','        action(helper);\n'))
p('overlay/11_GF_FARM/people/player.c',('((s32 (*)())player_advance_state)()','player_advance_state(player)'))
# the test program's scripts: another area, one of the farm's modes, a story flag, the clock (pc/main.c)
p('overlay/11_GF_FARM/farm_main.c',('        game_state.globalFlags &= ~GLOBAL_FLAG_TRANSITION;\n        switch (farm_area.mode.eventMode) {','        game_state.globalFlags &= ~GLOBAL_FLAG_TRANSITION;\n#ifdef HOSTTEST\n        if (farm_area.mode.eventMode == FARM_MODE_EXIT_ARRIVE && hle_season && game_state.progress.clock.date.season != hle_season - 1) { game_state.progress.clock.date.season = hle_season - 1; estate_season_refresh(); hle_season = 0; }\n#endif\n        switch (farm_area.mode.eventMode) {'),('void farm_run_on_scratchpad(void) {\n','''#ifdef HOSTTEST
static int hle_season;
#endif
void farm_run_on_scratchpad(void) {
#ifdef HOSTTEST
    extern int hle_goto(int *); int g[4]; switch (farm_area.mode.eventMode == FARM_MODE_IDLE && !(game_state.globalFlags & (GLOBAL_FLAG_PAUSED | GLOBAL_FLAG_MENU_OPEN | GLOBAL_FLAG_TRANSITION)) && game_state.requests.state == 0 ? hle_goto(g) : 0) {
    case 1: { static FarmZone z; z.id = g[0]; z.event = ZONE_EVENT_NONE; z.facing = 999; z.entry.x = g[1]; z.entry.y = g[2]; z.entry.z = g[3]; current_zone = &z; farm_area.mode.eventMode = FARM_MODE_EXIT_LOAD; game_state.player.stateFlags |= PLAYER_FLAG_SCENE_CHANGE; game_state.globalFlags |= GLOBAL_FLAG_PAUSED; } break;
    case 2: { if (g[0] == 1) game_state.progress.clock.time.hm.hour = g[1]; else if (g[0] == 2) { hle_season = g[1] + 1; game_state.progress.clock.date.day = g[2]; } else if (g[0] == 3) game_state.world.weather = g[1]; else if (g[0] == 4) game_state.player.gold = g[1]; } break;
    case 3: farm_area.mode.eventMode = g[0]; fade_start_out(10, 0, 2); break;
    case 4: event_flag_set(g[0], 1); break; }
#endif
'''))
# a helper drawn before its sprite is loaded: the console read address 0
p('main/graphics/anim.c',('    if (state->status & ANIM_STATUS_PAUSED)\n    {\n        return;\n    }\n    anim = &state->ranges[state->animation];\n    frame = &ANIM_FRAMES(state, anim)[state->frame];\n    flags','    if (state->status & ANIM_STATUS_PAUSED || !state->ranges)\n    {\n        return;\n    }\n    anim = &state->ranges[state->animation];\n    frame = &ANIM_FRAMES(state, anim)[state->frame];\n    flags'),('    frame = &ANIM_FRAMES(sprite, &sprite->ranges[anim])[frameIndex];\n    if (frame->parts > ANIM_NO_PARTS) {\n        return prim;','    if (!sprite->ranges) return prim;\n    frame = &ANIM_FRAMES(sprite, &sprite->ranges[anim])[frameIndex];\n    if (frame->parts > ANIM_NO_PARTS) {\n        return prim;'))
# a text at address 0 (the name of an animal that is not there): nothing to draw
p('main/text/text.c',("        if (*text == TEXT_END)\n        {\n            if (mode != 0 && nested == 0 && !fast)","        { static const u16 none[2] = { TEXT_END, TEXT_END }; if ((u32)text < 0x10000) text = (u16 *)none; }\n        if (*text == TEXT_END)\n        {\n            if (mode != 0 && nested == 0 && !fast)"))
# cheats (the launcher's list): never tired, plenty of gold, the clock stands still
p('overlay/11_GF_FARM/farm_frame.c',('    zone_action_result = 2;\n    clock_frame_update();\n    clock_tick_minute();','    extern int g_optCheat;\n    zone_action_result = 2;\n    if (g_optCheat & 1) { game_state.player.stamina = game_state.player.maxStamina; game_state.player.fatigue = 0; }\n    if (g_optCheat & 2 && game_state.player.gold < 900000) game_state.player.gold = 900000;\n    clock_frame_update();\n    if (g_optCheat & 4 && !clock_is_pending()) game_state.system.clockFrames = 0;\n    clock_tick_minute();'))
p('main/main.c',('    if (main_put_env_enabled == 1) {\n        PutDispEnv(&current_frame->dispEnv);','    if (main_put_env_enabled == 1) {\n        extern int hle_skip(void);\n        if (hle_skip()) return;'))
p('main/main.c',('    DrawOTag(&current_frame->ot[FRAME_OT_DEPTH - 1]);','    { extern int hle_empty(const u_long *, int), hle_program_is_farm(void); extern void hle_world(int);\n      hle_world(hle_program_is_farm() && (current_frame->otTags[2] == 0 || hle_empty(current_frame->otTags[2], current_frame->otTagCounts[2])));\n      DrawOTag(&current_frame->ot[FRAME_OT_DEPTH - 1]); hle_world(0); }'),('        DrawOTag(current_frame->otTags[0] + current_frame->otTagCounts[0] - 1);\n    }\n    DrawOTag(active_ot + 1);\n','        DrawOTag(current_frame->otTags[0] + current_frame->otTagCounts[0] - 1);\n    }\n    DrawOTag(active_ot + 1);\n    PutDispEnv(&frame_records[current_frame == frame_records].dispEnv);\n    { extern void hle_drawn(void); hle_drawn(); }\n'))
# the Indonesian disc's texts (src/hle.c, hle_tr)
p('main/text/text_bank.h',('#define LOCALIZED(message) ((u16 *)(text_bank_starts.messages + (u32)(message)))','extern const u16 *hle_tr(const void *);\n#define LOCALIZED(message) ((u16 *)hle_tr((void *)(text_bank_starts.messages + (u32)(message))))'),
  ('#define LOCALIZED_NAME(name) ((u16 *)(text_bank_starts.names + NAME_OFFSET(name)))','#define LOCALIZED_NAME(name) ((u16 *)hle_tr((void *)(text_bank_starts.names + NAME_OFFSET(name))))'),
  ('#define TEXT_AT_OFFSET(offset) ((u16 *)((u8 *)&text_bank + (offset)))','#define TEXT_AT_OFFSET(offset) ((u16 *)hle_tr((u8 *)&text_bank + (offset)))'))
p('overlay/11_GF_FARM/field/mine.c',('&mine_messages[messageOffset / 2]);','(u16 *)hle_trMine(mine_messages) + messageOffset / 2);'),('static unsigned short mine_messages[68] = {','extern const u16 *hle_trMine(const u16 *);\nstatic unsigned short mine_messages[68] = {'))
# the Indonesian texts are written for letters 7 pixels apart, the English ones for 8
p('main/text/text.c',('            text_pen_x += 8 + text_spacing_x;','            text_pen_x += (hle_language() ? 7 : 8) + text_spacing_x;'),('            width += size / 512;','            width += hle_language() ? size * 7 / 4096 : size / 512;'),
  ('static u16 *text_advance_line(u16 *text, s32 line);','extern int hle_language(void);\nstatic u16 *text_advance_line(u16 *text, s32 line);'))
p('main/text/text.c',('    u16 *src = weekday_text_codes + weekday * 3;','    extern const u16 *hle_trWeekday(int, const u16 *); const u16 *src = hle_trWeekday(weekday, weekday_text_codes + weekday * 3);'))
p('overlay/11_GF_FARM/menu/status_pages.c',('    text_draw_semi(text, status_day_text, 272, y,','    { extern int hle_language(void); x = hle_language() ? 267 : 272; }\n    text_draw_semi(text, status_day_text, x, y,'))
# test program only (SFXLOG=1): every sound effect that starts
# test program only: NOLOGO=1 leaves the logo out of the title screen (tools/art.py takes the logo as the difference of two runs)
p('overlay/27_GF_TITLE/title.c',*[('static void title_draw_logo_%s(s16 %s) {\n'%(k,k),'static void title_draw_logo_%s(s16 %s) {\n#ifdef HOSTTEST\n    { extern char *getenv(const char *); if (getenv("NOLOGO")) return; }\n#endif\n'%(k,k)) for k in ('slide','drop','wipe')])
p('main/sound/sound.c',('    SsUtKeyOnV(voice, vabId, prog, tone, note, fine, voll, volr);\n','#ifdef HOSTTEST\n    { extern void hle_log(const char *, ...); extern char *getenv(const char *); if (getenv("SFXLOG")) hle_log("SFX %d vab %d prog %d tone %d vol %d voice %d\\n", id, vabId, prog, tone, voll, voice); }\n#endif\n    { int r = SsUtKeyOnV(voice, vabId, prog, tone, note, fine, voll, volr);\n#ifdef HOSTTEST\n    extern void hle_log(const char *, ...); extern char *getenv(const char *); extern unsigned char _svm_cur[], _svm_vab_used[]; extern unsigned char *_svm_tn, *_svm_pg, *_svm_vh; int k; if (getenv("SFXLOG")) { hle_log(" -> %d, cur", r); for (k = 0; k < 28; k++) hle_log(" %x", _svm_cur[k]); hle_log(" used %x %x %x pg", _svm_vab_used[0], _svm_vab_used[1], _svm_vab_used[2]); for (k = 0; k < 16; k++) hle_log(" %x", _svm_pg[prog * 16 + k]); hle_log("\\n"); }\n#endif\n    }\n'))
p('main/sound/sound.c',('        sound_vab_stream_setup(vab_ids[vab_slot]);\n','        sound_vab_stream_setup(vab_ids[vab_slot]);\n#ifdef HOSTTEST\n        { extern void hle_log(const char *, ...); extern char *getenv(const char *); if (getenv("SFXLOG")) hle_log("VAB entry %d slot %d id %d header at %x, %d bytes\\n", CURRENT_SOUND, vab_slot, vab_ids[vab_slot], sound_write_ptr, SOUND_OFFSET(1) - SOUND_OFFSET(0)); }\n#endif\n'))
p('main/sound/sound_request.c',('    master_fader.ready = 0;\n','    master_fader.ready = 0;\n#ifdef HOSTTEST\n    { extern void hle_log(const char *, ...); extern char *getenv(const char *); if (getenv("SFXLOG")) hle_log("SOUND request %d\\n", request); }\n#endif\n'))
# the picture is drawn at once when the step is done, and shown when it is drawn: waiting for the next blank cost a third of the time on the phone. (The display area of a frame shows what the other one has drawn)
p('main/main.c',('            vsync_pending_callback = main_draw_ots;\n','            if (main_put_env_enabled == 1) main_draw_ots(); else vsync_pending_callback = main_draw_ots;\n'))
