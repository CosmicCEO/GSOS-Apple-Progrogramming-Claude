// cidergs-headless: run the KEGS IIgs core with no window and drive it over JSON lines.
//
//   cgh [--rom PATH] [--speed 0-3] [--realtime] [--accurate] [KEGS options such as -s7d1 disk.po, -cfg file]
//   Config file: -cfg FILE, default ./cgh.kegs; created if missing (ROM and speed are written only then).
//
// stdin : one JSON object per line, {"cmd": "...", ...}
// stdout: one JSON object per line, {"ok": true, ...} or {"ok": false, "error": "..."}
// stderr: everything the emulator core prints.
#include "defc.h"
#include <unistd.h>
#include "png.h"

extern int g_headless_force_fast, g_headless_nosleep, g_limit_speed, g_rom_version, g_zip_speed_mhz, g_fast_disk_emul_en;
extern double g_sim_mhz, g_projected_pmhz, g_zip_pmhz;
extern word32 g_c036_val_speed;
extern int g_code_red, g_code_yellow;
extern byte *g_memory_ptr, *g_slow_memory_ptr;
extern word32 g_mem_size_total;
extern int g_kbd_paste_rd_pos, g_kbd_paste_wr_pos;
extern word32 g_vbl_count, g_cur_a2_stat;
extern Kimage g_mainwin_kimage;
extern int parse_argv(int argc, char **argv, int slashes_to_find);
extern int config_add_argv_override(const char *str1, const char *str2);

static FILE *g_out;

// ---- tiny JSON object parser: flat objects, string / number / bool / null values ----
typedef struct { char *key; char *s; double n; char type; } Jkv;	// type: s n b z
typedef struct { Jkv kv[24]; int num; } Json;

static char *jstr(char *p, char **end)	// p at opening quote; unescapes in place
{
	char *w = ++p, *r = p, *start = p;
	while(*r && *r != '"') {
		if(*r == '\\' && r[1]) {
			r++;
			switch(*r) {
			case 'n': *w++ = '\n'; break;
			case 'r': *w++ = '\r'; break;
			case 't': *w++ = '\t'; break;
			case 'b': *w++ = '\b'; break;
			case 'f': *w++ = '\f'; break;
			case 'u': {
				unsigned v = 0; int i;
				for(i = 1; i <= 4 && r[i]; i++) v = v * 16 + (unsigned)(r[i] <= '9' ? r[i] - '0' : (r[i] | 32) - 'a' + 10);
				*w++ = (v < 0x80) ? (char)v : '?';	// only 7-bit ASCII reaches the IIgs keyboard
				r += 4; break; }
			default: *w++ = *r;
			}
			r++;
		} else {
			*w++ = *r++;
		}
	}
	if(*r != '"') return 0;
	*w = 0;
	*end = r + 1;
	return start;
}

static int jparse(char *p, Json *j)
{
	j->num = 0;
	while(*p == ' ' || *p == '\t') p++;
	if(*p++ != '{') return 1;
	for(;;) {
		Jkv *kv;
		while(*p == ' ' || *p == '\t' || *p == ',') p++;
		if(*p == '}') return 0;
		if(*p != '"' || j->num >= 24) return 1;
		kv = &j->kv[j->num];
		if(!(kv->key = jstr(p, &p))) return 1;
		while(*p == ' ' || *p == '\t') p++;
		if(*p++ != ':') return 1;
		while(*p == ' ' || *p == '\t') p++;
		kv->s = 0; kv->n = 0;
		if(*p == '"') {
			kv->type = 's';
			if(!(kv->s = jstr(p, &p))) return 1;
		} else if(!strncmp(p, "true", 4)) { kv->type = 'b'; kv->n = 1; p += 4; }
		else if(!strncmp(p, "false", 5)) { kv->type = 'b'; p += 5; }
		else if(!strncmp(p, "null", 4)) { kv->type = 'z'; p += 4; }
		else {
			char *e;
			kv->n = strtod(p, &e);
			if(e == p) return 1;
			kv->type = 'n'; p = e;
		}
		j->num++;
	}
}

static Jkv *jget(Json *j, const char *key)
{
	int i;
	for(i = 0; i < j->num; i++) if(!strcmp(j->kv[i].key, key)) return &j->kv[i];
	return 0;
}
static const char *jstring(Json *j, const char *key)
{
	Jkv *k = jget(j, key);
	return (k && k->type == 's') ? k->s : 0;
}
static double jnum(Json *j, const char *key, double def)
{
	Jkv *k = jget(j, key);
	return (k && (k->type == 'n' || k->type == 'b')) ? k->n : def;
}

static void out_str(const char *s)
{
	fputc('"', g_out);
	for(; *s; s++) {
		unsigned char c = (unsigned char)*s;
		if(c == '"' || c == '\\') { fputc('\\', g_out); fputc(c, g_out); }
		else if(c == '\n') fputs("\\n", g_out);
		else if(c == '\r') fputs("\\r", g_out);
		else if(c == '\t') fputs("\\t", g_out);
		else if(c < 0x20 || c >= 0x7f) fprintf(g_out, "\\u%04x", c);
		else fputc(c, g_out);
	}
	fputc('"', g_out);
}
static void reply_err(const char *msg)
{
	fputs("{\"ok\":false,\"error\":", g_out); out_str(msg); fputs("}\n", g_out); fflush(g_out);
}

// ---- emulation helpers ----
static int g_fatal = 0;
// Speed guard: the core can drop out of the requested speed (right mouse button and F6 cycle
// 0/1/2.8/8 MHz; the F4 panel and config reloads can change it). Re-assert before every frame.
static int g_speed_target = 0;			// 0 = Unlimited
static long g_speed_flips_blocked = 0;

static int run_frames(long n)
{
	long i;
	for(i = 0; i < n; i++) {
		int ret;
		if(g_limit_speed != g_speed_target) { g_speed_flips_blocked++; g_limit_speed = g_speed_target; }
		ret = run_16ms();
		if(ret) { g_fatal = ret; return ret; }
	}
	return 0;
}

static int paste_pending(void) { return g_kbd_paste_wr_pos > g_kbd_paste_rd_pos; }

static void reply_ok_frames(long frames)
{
	fprintf(g_out, "{\"ok\":true,\"frames\":%ld,\"vbl\":%u,\"fatal\":%d}\n", frames, (unsigned)g_vbl_count, g_fatal);
	fflush(g_out);
}

static void reply_screen(int ok, int found, long frames)
{
	fprintf(g_out, "{\"ok\":%s,\"found\":%s,\"frames\":%ld,\"shr\":%s,\"text_mode\":%s,\"text\":",
		ok ? "true" : "false", found ? "true" : "false", frames,
		(g_cur_a2_stat & ALL_STAT_SUPER_HIRES) ? "true" : "false",
		(g_cur_a2_stat & ALL_STAT_TEXT) ? "true" : "false");
	out_str(cfg_text_screen_str());
	fputs("}\n", g_out); fflush(g_out);
}

static void do_status(void)
{
	int slot, drive;
	fprintf(g_out, "{\"ok\":true,\"vbl\":%u,\"limit_speed\":%d,\"zip_mhz\":%d,\"sim_mhz\":%.1f,"
		"\"projected_mhz\":%.1f,\"cpu_fast\":%s,\"speed_target\":%d,\"speed_flips_blocked\":%ld,"
		"\"force_fast\":%s,\"code_red\":%d,\"code_yellow\":%d,\"rom_version\":%d,\"fatal\":%d,\"disks\":{",
		(unsigned)g_vbl_count, g_limit_speed, g_zip_speed_mhz, g_sim_mhz, g_projected_pmhz,
		(g_c036_val_speed & 0x80) ? "true" : "false", g_speed_target, g_speed_flips_blocked,
		g_headless_force_fast ? "true" : "false", g_code_red, g_code_yellow, g_rom_version, g_fatal);
	int first = 1;
	for(slot = 5; slot <= 7; slot++) {
		for(drive = 0; drive < (slot == 7 ? 8 : 2); drive++) {
			const char *p = cfg_mounted_disk_path(slot, drive);
			if(p && *p) {
				fprintf(g_out, "%s\"s%dd%d\":", first ? "" : ",", slot, drive + 1);
				out_str(p); first = 0;
			}
		}
	}
	fputs("}}\n", g_out); fflush(g_out);
}

// ---- redraw watch: the 640x400 picture inside the border, compared with a saved copy ----
static unsigned int g_mark[640 * 400];
static unsigned g_mark_vbl = 0;

static int take_mark(void)
{
	Kimage *k = &g_mainwin_kimage;
	int y;
	if(k->a2_width_full < 672 || k->a2_height_full < 432) return 1;
	for(y = 0; y < 400; y++) memcpy(&g_mark[y * 640], &k->wptr[(y + 32) * k->a2_width_full + 32], 640 * 4);
	return 0;
}

// pixels that differ from the mark
static long mark_diff(void)
{
	Kimage *k = &g_mainwin_kimage;
	long n = 0;
	int x, y;
	for(y = 0; y < 400; y++) {
		const unsigned int *a = &g_mark[y * 640], *b = &k->wptr[(y + 32) * k->a2_width_full + 32];
		if(memcmp(a, b, 640 * 4)) for(x = 0; x < 640; x++) n += a[x] != b[x];
	}
	return n;
}

static void handle(Json *j)
{
	const char *cmd = jstring(j, "cmd"), *s;
	if(!cmd) { reply_err("missing cmd"); return; }

	if(!strcmp(cmd, "run")) {
		double secs = jnum(j, "seconds", -1);
		long n = secs >= 0 ? (long)(secs * 60.0) : (long)jnum(j, "frames", 1);
		run_frames(n); reply_ok_frames(n);
	} else if(!strcmp(cmd, "type")) {
		long frames = 0, guard;
		s = jstring(j, "text");
		if(!s) { reply_err("type needs text"); return; }
		for(; *s; s++) {
			guard = 0;
			while(adb_paste_add_buf((word32)(unsigned char)*s) && guard++ < 6000) { run_frames(1); frames++; }
		}
		if(jnum(j, "nowait", 0)) {		// type-ahead: queue the keys and return; the program reads them when it can
			fprintf(g_out, "{\"ok\":true,\"queued\":%d,\"frames\":%ld,\"vbl\":%u,\"fatal\":%d}\n",
				g_kbd_paste_wr_pos - g_kbd_paste_rd_pos, frames, (unsigned)g_vbl_count, g_fatal);
			fflush(g_out);
			return;
		}
		for(guard = 0; paste_pending() && guard < 6000; guard++) { run_frames(1); frames++; }
		if(paste_pending()) { reply_err("keyboard did not accept all text"); return; }
		run_frames(4); frames += 4;		// let the program read the last key
		reply_ok_frames(frames);
	} else if(!strcmp(cmd, "key")) {		// raw ADB key code, e.g. 0x37 Command(Apple), 0x3a Option
		int code = (int)jnum(j, "code", -1);
		Jkv *down = jget(j, "down");
		if(code < 0) { reply_err("key needs code"); return; }
		if(!down) { adb_key_event(code, 0); run_frames(2); adb_key_event(code, 1); run_frames(2); }
		else { adb_key_event(code, down->n ? 0 : 1); run_frames(2); }
		reply_ok_frames(4);
	} else if(!strcmp(cmd, "hotkey")) {	// {"key":"o","apple":true,"option":false,"ctrl":false,"shift":false}
		static const char *mods[] = { "apple", "option", "ctrl", "shift" };
		static const int mcode[] = { 0x37, 0x3a, 0x36, 0x38 };
		long frames = 0, guard;
		int i;
		s = jstring(j, "key");
		if(!s || !*s) { reply_err("hotkey needs key"); return; }
		for(i = 0; i < 4; i++) if(jnum(j, mods[i], 0)) { adb_key_event(mcode[i], 0); run_frames(2); frames += 2; }
		guard = 0;
		while(adb_paste_add_buf((word32)(unsigned char)*s) && guard++ < 600) { run_frames(1); frames++; }
		for(guard = 0; paste_pending() && guard < 600; guard++) { run_frames(1); frames++; }
		run_frames(4); frames += 4;
		for(i = 3; i >= 0; i--) if(jnum(j, mods[i], 0)) { adb_key_event(mcode[i], 1); run_frames(2); frames += 2; }
		reply_ok_frames(frames);
	} else if(!strcmp(cmd, "peek")) {	// {"addr":0x00xxxx-0x8fffff or 0xe00000-0xe1ffff, "len":N<=4096} -> hex
		long a = (long)jnum(j, "addr", -1), n = (long)jnum(j, "len", 16), i;
		const byte *p;
		if(n < 1 || n > 4096) { reply_err("peek: len 1-4096"); return; }
		if(a >= 0 && a + n <= (long)g_mem_size_total) p = g_memory_ptr + a;
		else if(a >= 0xe00000 && a + n <= 0xe20000) p = g_slow_memory_ptr + (a - 0xe00000);
		else { reply_err("peek: address outside RAM"); return; }
		fputs("{\"ok\":true,\"hex\":\"", g_out);
		for(i = 0; i < n; i++) fprintf(g_out, "%02x", p[i]);
		fputs("\"}\n", g_out); fflush(g_out);
	} else if(!strcmp(cmd, "find")) {	// search RAM for ASCII text, return text after each match (CR shown as \n)
		const byte *base = g_memory_ptr, *end = g_memory_ptr + g_mem_size_total, *q;
		long after = (long)jnum(j, "after", 200), max = (long)jnum(j, "max", 8), found = 0, i;
		int hi = jget(j, "high") ? 1 : 0;	// also match with the high bit set on every byte (Apple II text)
		size_t nl;
		s = jstring(j, "text");
		if(!s || !*s) { reply_err("find needs text"); return; }
		nl = strlen(s);
		if(after < 0) after = 0;
		if(after > 2000) after = 2000;
		fputs("{\"ok\":true,\"matches\":[", g_out);
		for(q = base; found < max && q + nl <= end; q++) {
			size_t k;
			if(*q != (byte)(s[0] | (hi ? 0x80 : 0))) continue;
			for(k = 1; k < nl; k++) if(q[k] != (byte)(s[k] | (hi ? 0x80 : 0))) break;
			if(k < nl) continue;
			fprintf(g_out, "%s{\"addr\":%ld,\"text\":", found ? "," : "", (long)(q - base));
			{
				char buf[2100]; long len = 0;
				for(i = 0; i < nl + after && q + i < end; i++) {
					byte c = q[i] & 0x7f;
					if(c == 13) c = 10;
					else if(c < 32 && c != 10) c = ' ';
					buf[len++] = (char)c;
				}
				buf[len] = 0; out_str(buf);
			}
			fputc('}', g_out); found++;
		}
		fputs("]}\n", g_out); fflush(g_out);
	} else if(!strcmp(cmd, "screen")) {
		reply_screen(1, 0, 0);
	} else if(!strcmp(cmd, "wait_text")) {
		long max = (long)jnum(j, "max_frames", 3600), n = 0;
		int found = 0;
		s = jstring(j, "text");
		if(!s) { reply_err("wait_text needs text"); return; }
		for(;;) {
			if(strstr(cfg_text_screen_str(), s)) { found = 1; break; }
			if(n >= max) break;
			run_frames(4); n += 4;
		}
		reply_screen(1, found, n);
	} else if(!strcmp(cmd, "mark")) {	// remember the picture; "watch" times changes from here
		if(take_mark()) { reply_err("no picture yet"); return; }
		g_mark_vbl = g_vbl_count; reply_ok_frames(0);
	} else if(!strcmp(cmd, "watch")) {	// run until the picture is still for "quiet" frames, at most "max"
		long max = (long)jnum(j, "max", 3600), quiet = (long)jnum(j, "quiet", 120), ignore = (long)jnum(j, "ignore", 60);
		long i, idle = 0, first = -1, last = -1;
		for(i = 0; i < max && idle < quiet; i++) {
			if(run_frames(1)) break;
			idle++;
			if(mark_diff() > ignore) {
				last = (long)(g_vbl_count - g_mark_vbl);
				if(first < 0) first = last;
				take_mark(); idle = 0;
			}
		}
		fprintf(g_out, "{\"ok\":true,\"first\":%ld,\"last\":%ld,\"frames\":%ld,\"settled\":%s,\"fatal\":%d}\n",
			first, last, i, idle >= quiet ? "true" : "false", g_fatal);
		fflush(g_out);
	} else if(!strcmp(cmd, "png")) {
		Kimage *k = &g_mainwin_kimage;
		s = jstring(j, "path");
		if(!s) { reply_err("png needs path"); return; }
		if(png_write_rgb(s, k->wptr, k->a2_width_full, k->a2_height_full, k->a2_width_full)) { reply_err("cannot write png"); return; }
		fprintf(g_out, "{\"ok\":true,\"width\":%d,\"height\":%d}\n", k->a2_width_full, k->a2_height_full);
		fflush(g_out);
	} else if(!strcmp(cmd, "mount")) {
		int slot = (int)jnum(j, "slot", 7), drive = (int)jnum(j, "drive", 1) - 1;
		s = jstring(j, "path");
		if(!s || access(s, R_OK)) { reply_err("mount: path missing or unreadable"); return; }
		if(slot < 5 || slot > 7 || drive < 0) { reply_err("mount: bad slot/drive"); return; }
		insert_disk(slot, drive, s, 0, 0, -1, 0);
		do_status();
	} else if(!strcmp(cmd, "eject")) {
		cfg_eject_disk((int)jnum(j, "slot", 7), (int)jnum(j, "drive", 1) - 1);
		do_status();
	} else if(!strcmp(cmd, "mouse")) {	// x,y in 640x400 screen pixels; button: false up, true down (ADB button 1 = bit 0; bit 1 would halt the core)
		Jkv *b = jget(j, "button"), *raw = jget(j, "buttons");
		int st = b && b->n ? 1 : 0, valid = b ? 1 : 0;
		if(raw) { st = (int)raw->n & 5; valid = 5; }	// bit 0 left, bit 2 right (right cycles speed; guarded). Bit 1 would halt, so masked.
		adb_update_mouse(&g_mainwin_kimage, (int)jnum(j, "x", 0), (int)jnum(j, "y", 0), st, valid);
		run_frames(2); reply_ok_frames(2);
	} else if(!strcmp(cmd, "click")) {
		int x = (int)jnum(j, "x", 0), y = (int)jnum(j, "y", 0), twice = (int)jnum(j, "count", 1), i;
		adb_update_mouse(&g_mainwin_kimage, x, y, 0, 0); run_frames(3);
		for(i = 0; i < twice; i++) {
			adb_update_mouse(&g_mainwin_kimage, x, y, 1, 1); run_frames(3);
			adb_update_mouse(&g_mainwin_kimage, x, y, 0, 1); run_frames(3);
		}
		reply_ok_frames(3 + 6 * twice);
	} else if(!strcmp(cmd, "reset")) {
		do_hard_reset(); run_frames(1); g_fatal = 0; reply_ok_frames(1);
	} else if(!strcmp(cmd, "speed")) {
		g_speed_target = (int)jnum(j, "value", g_speed_target) & 3;
		g_limit_speed = g_speed_target;
		if(jget(j, "zip_mhz")) { g_zip_speed_mhz = (int)jnum(j, "zip_mhz", 16); setup_zip_speeds(); }
		do_status();
	} else if(!strcmp(cmd, "status")) {
		do_status();
	} else if(!strcmp(cmd, "quit")) {
		fputs("{\"ok\":true}\n", g_out); fflush(g_out); exit(0);
	} else {
		reply_err("unknown cmd");
	}
}

int main(int argc, char **argv)
{
	char **kargv = calloc((size_t)argc + 8, sizeof(char *));
	int kargc = 0, i, realtime = 0;
	const char *rom = 0, *cfg = 0, *speed = "0";
	int accurate = 0;
	char *line;
	size_t cap = 8u << 20;

	// Protocol goes to the original stdout; the core's printf noise goes to stderr.
	g_out = fdopen(dup(1), "w");
	dup2(2, 1);
	setvbuf(g_out, 0, _IOLBF, 0);

	kargv[kargc++] = argv[0];
	for(i = 1; i < argc; i++) {
		if(!strcmp(argv[i], "--rom") && i + 1 < argc) rom = argv[++i];
		else if(!strcmp(argv[i], "--speed") && i + 1 < argc) speed = argv[++i];
		else if(!strcmp(argv[i], "--realtime")) realtime = 1;
		else if(!strcmp(argv[i], "--accurate")) accurate = 1;
		else {
			if(!strcmp(argv[i], "-cfg") && i + 1 < argc) cfg = argv[i + 1];
			kargv[kargc++] = argv[i];
		}
	}
	if(rom && access(rom, R_OK)) { reply_err("ROM file not found or unreadable"); return 1; }
	g_headless_nosleep = !realtime;
	g_headless_force_fast = !accurate;
	g_speed_target = atoi(speed) & 3;
	// KEGS stops if its config file is missing. Create one (ROM and speed go in it) when it does not exist.
	if(!cfg) { cfg = "cgh.kegs"; kargv[kargc++] = "-cfg"; kargv[kargc++] = (char *)cfg; }
	if(access(cfg, F_OK)) {
		FILE *cf = fopen(cfg, "w");
		if(!cf) { reply_err("cannot create config file"); return 1; }
		fprintf(cf, "# KEGS configuration file version 1.07\n\n");
		if(rom) fprintf(cf, "g_cfg_rom_path = %s\n", rom);
		fprintf(cf, "g_limit_speed = %s\ng_status_enable = 0\n", speed);
		fclose(cf);
	}
	if(parse_argv(kargc, kargv, 1)) { reply_err("bad arguments"); return 1; }
	if(kegs_init(24, 1280, 1024, 1)) { reply_err("kegs_init failed (ROM missing?)"); return 1; }
	video_set_red_mask(0xff0000);
	video_set_green_mask(0x00ff00);
	video_set_blue_mask(0x0000ff);
	video_set_palette();
	g_limit_speed = g_speed_target;

	line = malloc(cap);
	fputs("{\"ok\":true,\"ready\":true}\n", g_out); fflush(g_out);
	while(fgets(line, (int)cap, stdin)) {
		Json j;
		if(line[strspn(line, " \t\r\n")] == 0) continue;
		if(jparse(line, &j)) { reply_err("bad json"); continue; }
		handle(&j);
	}
	return 0;
}
