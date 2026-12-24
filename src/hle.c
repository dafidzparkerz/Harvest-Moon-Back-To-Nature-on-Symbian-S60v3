/* The console around the game: interrupts, clock, pads, events, disc drive, memory cards and the change from one program to the next.
   Nothing here runs by itself: interrupts are looked for (hle_poll) wherever the game waits or lets them in again. */
#include "plat_api.h"
#include "spad.h"
#include "state.h"
NOSAVE char g_dir[256];
#include <kernel.h>
#include <stdarg.h>
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned u32; typedef unsigned long long u64; typedef long long s64;
void *memcpy(void *, const void *, __SIZE_TYPE__); void *memset(void *, int, __SIZE_TYPE__); int memcmp(const void *, const void *, __SIZE_TYPE__);
unsigned g_scratch[256] __attribute__((aligned(1024))); 

/* ---- small library ---- */
static int fmt(char *o, int cap, const char *f, const u32 *a) { int n = 0;
#define PUT(c) { if (n < cap - 1) o[n] = c; n++; }
	for (; *f; f++) { int w = 0, z = 0, left = 0, i = 0, neg = 0; char t[16]; u32 v; if (*f != '%') { PUT(*f); continue; } f++; if (*f == '-') { left = 1; f++; } if (*f == '0') z = 1; while (*f >= '0' && *f <= '9') w = w * 10 + *f++ - '0'; while (*f == 'l' || *f == 'h') f++;
		if (*f == '%') { PUT('%'); continue; } if (*f == 'c') { PUT((char)*a++); continue; }
		if (*f == 's') { const char *s = (const char *)*a++; int l = 0; if (!s) s = "(null)"; while (s[l]) l++; if (!left) for (i = l; i < w; i++) PUT(' '); for (i = 0; i < l; i++) PUT(s[i]); if (left) for (; i < w; i++) PUT(' '); continue; }
		v = *a++; if (*f == 'd' || *f == 'i') { if ((int)v < 0) { neg = 1; v = -v; } } else if (*f != 'u' && *f != 'x' && *f != 'X' && *f != 'p') continue;
		if (*f == 'x' || *f == 'X' || *f == 'p') do t[i++] = "0123456789abcdef"[v & 15]; while (v >>= 4); else do t[i++] = '0' + v % 10; while (v /= 10);
		if (neg) { if (z) { PUT('-'); w--; } else t[i++] = '-'; } if (!left) for (; w > i; w--) PUT(z ? '0' : ' '); neg = i; while (i) PUT(t[--i]); if (left) for (; w > neg; w--) PUT(' '); }
	o[n < cap ? n : cap - 1] = 0; return n; }
void hle_log(const char *f, ...) { char b[300]; va_list a; va_start(a, f); fmt(b, sizeof b, f, (const u32 *)a); plat_log(b); }
int hle_printf(const char *f, ...) { char b[300]; va_list a; va_start(a, f); fmt(b, sizeof b, f, (const u32 *)a); plat_log(b); return 0; }
int hle_sprintf(char *o, const char *f, ...) { va_list a; va_start(a, f); return fmt(o, 240, f, (const u32 *)a); }
/* null pointers: address 0 could be read on the console */
int hle_strcmp(const char *a, const char *b) { if (!a) a = ""; if (!b) b = ""; while (*a && *a == *b) a++, b++; return (u8)*a - (u8)*b; }
int hle_strncmp(const char *a, const char *b, int n) { if (!a) a = ""; if (!b) b = ""; for (; n > 0; n--, a++, b++) { if (*a != *b) return (u8)*a - (u8)*b; if (!*a) break; } return 0; }
char *hle_strcpy(char *d, const char *s) { char *r = d; if (!s) s = ""; while ((*d++ = *s++)) ; return r; }
int hle_strlen(const char *s) { int n = 0; if (!s) return 0; while (s[n]) n++; return n; }
char *hle_strcat(char *d, const char *s) { hle_strcpy(d + hle_strlen(d), s); return d; }
char *hle_strncpy(char *d, const char *s, int n) { int i = 0; if (!s) s = ""; for (; i < n && s[i]; i++) d[i] = s[i]; for (; i < n; i++) d[i] = 0; return d; }
int hle_abs(int v) { return v < 0 ? -v : v; }
int hle_toupper(int c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }
void bzero(void *p, int n) { memset(p, 0, n); }

/* ---- interrupts ---- */
/* the clock of the game: it stands still while the save state window is open, and goes on from the time of a loaded state */
static NOSAVE s64 s_off; static NOSAVE int s_stop; static NOSAVE u64 s_held; static u64 now(void) { return s_stop ? s_held : plat_us() + s_off; }
u64 hle_now(void) { return now(); } void hle_setNow(u64 t) { s_held = t; } void hle_away(int begin) { if (begin) { s_held = now(); s_stop = 1; } else if (s_stop) { s_off = s_held - plat_us(); s_stop = 0; } }
static NOSAVE int in_irq; static int crit; static int s_got; static u32 s_polls;
#define VB_US 16718
static u64 s_next; static int s_vb, s_seen; static void (*vb_cb)(void);
static void pad_put(void); static int cd_poll(void); static int ev_poll(void);
static void sequencer(void);
static void vblank(void) { s_vb++; pad_put(); if (vb_cb) vb_cb(); sequencer(); spu_sync(); }
void hle_quit(void);
void hle_poll(void) { u64 n; int k = 0;
	if (in_irq || crit) return; if (plat_quit()) hle_quit();
	in_irq = 1; s_polls++; n = now(); if (!s_next) s_next = n + VB_US;
	if (n > s_next + 30 * VB_US) s_next = n;                              /* the phone was busy elsewhere */
	while (n >= s_next) { vblank(); s_next += VB_US; s_got = 1; }
	while (k++ < 64 && (cd_poll() | ev_poll())) s_got = 1;
	gpu_vblank(); in_irq = 0; }
static unsigned cd_wait(u64 n);
/* an empty waiting loop of the game */
void hle_wait(void) { s_got = 0; hle_poll(); if (!s_got && !in_irq) { u64 n = now(); unsigned w = n < s_next ? (unsigned)(s_next - n) : 0, c = cd_wait(n); if (c < w) w = c; if (w) plat_sleep_us(w); hle_poll(); } }
int EnterCriticalSection(void) { int r = !crit; if (!in_irq) crit = 1; return r; }
void ExitCriticalSection(void) { if (in_irq) return; crit = 0; hle_poll(); }
static NOSAVED u64 s_workAt;                                             /* for 3D Reso AUTO: when the game's step began */
int VSync(int mode) { extern int VSync_(int); int r = VSync_(mode); if (mode == 2) s_workAt = now(); return r; }
int VSync_(int mode) { int t; if (mode < 0) { hle_poll(); return s_vb; } if (mode == 1) return (int)((now() / 64) & 0xffff);
	hle_poll(); if (mode == 0) t = s_vb + 1; else { t = s_seen + mode; if (t < s_vb - 3) t = s_vb; }
	if (in_irq) return 0; crit = 0; while (s_vb < t) hle_wait(); s_seen = mode ? t : s_vb; return 0; }          /* a picture that was late is made up for by the next ones: up to 3 blanks */
void *VSyncCallback(void (*f)(void)) { void *o = (void *)vb_cb; vb_cb = f; return o; }
int ResetCallback(void) { return 0; }
int StopCallback(void) { vb_cb = 0; return 0; }
void FlushCache(void) {}
/* counters: 1 counts picture lines */
static u64 s_line0; int GetRCnt(int s) { hle_poll(); return (s & 0xffff) == 1 ? (int)((now() - s_line0) * 15734 / 1000000) & 0xffff : 0; }
int ResetRCnt(int s) { if ((s & 0xffff) == 1) s_line0 = now(); return 1; } int SetRCnt(int s, u16 t, int m) { return ResetRCnt(s); } int StartRCnt(int s) { return 1; } int StopRCnt(int s) { return 1; }
/* the music: libsnd counts one step for each picture tick */
int _snd_seq_tick_env[8] = { 60, 1, 0, 0, 0x7f0000 }; static int s_ssOn; extern void SsSeqCalledTbyT(void); void SsStart(void) { s_ssOn = 1; } void SsStart2(void) { s_ssOn = 1; } void SsEnd(void) { s_ssOn = 0; }
static void sequencer(void) { if (s_ssOn) SsSeqCalledTbyT(); }
/* small things of the system */
void SetMem(int n) {} void SetDumpFnt(int n) {} int SetGraphDebug(int n) { return 0; } void ChangeClearPAD(int v) {} void SystemError(int c, int n) { hle_log("SystemError %c %d\n", c, n); }
int FntLoad(int x, int y) { return 0; } int FntOpen(int x, int y, int w, int h, int bg, int n) { return 0; } int FntPrint(const char *f, ...) { return 0; } u32 *FntFlush(int id) { return 0; }
int KanjiFntOpen(int x, int y, int w, int h, int dx, int dy, int cx, int cy, int bg, int n) { return 0; } void KanjiFntClose(void) {} int KanjiFntPrint(const char *f, ...) { return 0; } u32 *KanjiFntFlush(int id) { return 0; }
/* the circle of the bird of the opening (tools/patches.py), without floating point. angle x 2^28 (at most a few turns), sine x 2^30 */
int hle_sine(s64 a) { const s64 P = 843314857; int neg = 0, i; s64 x, r, s, q; while (a > P) a -= 2 * P; while (a < -P) a += 2 * P; if (a < 0) { a = -a; neg = 1; } if (a > P / 2) a = P - a; x = a << 2; q = x * x >> 30; r = s = x;
	for (i = 3; i < 16; i += 2) { r = -(r * q >> 30) * (0x40000000 / (i * (i - 1))) >> 30; s += r; } return neg ? -(int)s : (int)s; }
int SetSp(int v) { return v; }                                          /* the game puts its stack into the scratchpad for some calculations */
int SetIntrMask(int v) { return 0; } void *DMACallback(int c, void *f) { return 0; } void _patch_gte(void) {}

/* ---- pads: port 1 a digital pad, port 2 empty ---- */
static u8 *s_pad[2]; static int s_padOn;
static NOSAVE u8 h0[16], r0[16]; static NOSAVE unsigned carry, last;
/* what was pressed in the save state window is not for the game */
static void pad_forget(void) { int i; const volatile u8 *n = plat_key_counts(); for (i = 0; n && i < 16; i++) { h0[i] = n[i]; r0[i] = n[16 + i]; } carry = last = 0; }
static void pad_put(void) { const volatile u8 *n = plat_key_counts(); unsigned hit = 0, rel = 0, b, again; int i;
	if (!s_padOn || !s_pad[0]) return;
	for (i = 0; n && i < 16; i++) { u8 h = n[i], r = n[16 + i]; if ((signed char)(h - h0[i]) > 0) hit |= 1u << i; if (r != r0[i]) rel |= 1u << i; h0[i] = h; r0[i] = r; }
	b = plat_buttons() | hit | carry; again = last & rel & hit; b &= ~again; carry = again; last = b; b = ~b;      /* a short press still lasts one picture */
	s_pad[0][0] = 0; s_pad[0][1] = 0x41; s_pad[0][2] = b; s_pad[0][3] = b >> 8; if (s_pad[1]) s_pad[1][0] = 0xff; }
void PadInitDirect(u8 *a, u8 *b) { s_pad[0] = a; s_pad[1] = b; if (a) a[0] = 0xff; if (b) b[0] = 0xff; }
void PadStartCom(void) { s_padOn = 1; }
void PadStopCom(void) { s_padOn = 0; }
int PadGetState(int port) { return port == 0 ? 6 : 0; }
int PadInfoMode(int p, int t, int o) { return p == 0 && t == 1 ? 4 : 0; } int PadSetMainMode(int p, int o, int l) { return 1; } int PadChkVsync(void) { return 1; }
void PadSetAct(int p, u8 *t, int n) {}
int PadSetActAlign(int p, u8 *t) { return 1; }

/* ---- events ---- */
static struct { u32 desc; int spec, mode, on, got; int (*fn)(void); } s_ev[32]; static struct { u32 desc; int spec; } s_evq[8]; static int s_evn;
int OpenEvent(u32 desc, int spec, int mode, int (*fn)(void)) { int i; for (i = 0; i < 32; i++) if (!s_ev[i].desc) { s_ev[i].desc = desc; s_ev[i].spec = spec; s_ev[i].mode = mode; s_ev[i].fn = fn; s_ev[i].on = s_ev[i].got = 0; return i; } return -1; }
int CloseEvent(int e) { if ((u32)e < 32) s_ev[e].desc = 0; return 1; }
int EnableEvent(int e) { if ((u32)e < 32) s_ev[e].on = 1; return 1; }
int DisableEvent(int e) { if ((u32)e < 32) s_ev[e].on = 0; return 1; }
static void deliver(u32 desc, int spec) { if (s_evn < 8) { s_evq[s_evn].desc = desc; s_evq[s_evn++].spec = spec; } }
static int ev_poll(void) { int i, q; if (!s_evn) return 0; for (q = 0; q < s_evn; q++) for (i = 0; i < 32; i++) if (s_ev[i].desc == s_evq[q].desc && s_ev[i].spec == s_evq[q].spec && s_ev[i].on) { s_ev[i].got = 1; if (s_ev[i].fn) s_ev[i].fn(); } s_evn = 0; return 1; }
int TestEvent(int e) { if ((u32)e >= 32 || !s_ev[e].got) return 0; s_ev[e].got = 0; return 1; }
int WaitEvent(int e) { return 1; }


/* ---- memory card: one image in port 1, the usual 128 KB format of the emulators ---- */
static NOSAVE u8 s_card[0x20000]; static NOSAVE char s_cardPath[256]; static NOSAVE int s_cardOk;
#define DIR(b) (s_card + (b) * 128)
#define RD32(p) ((p)[0] | (p)[1] << 8 | (p)[2] << 16 | (p)[3] << 24)
static void wr32(u8 *p, u32 v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }
static void sum(u8 *f) { int i, x = 0; for (i = 0; i < 127; i++) x ^= f[i]; f[127] = x; }
static void freeBlock(int b) { u8 *d = DIR(b); memset(d, 0, 128); d[0] = 0xa0; d[8] = d[9] = 0xff; sum(d); }
static void cardFormat(void) { int i; memset(s_card, 0, sizeof s_card); s_card[0] = 'M'; s_card[1] = 'C'; sum(s_card); for (i = 1; i < 16; i++) freeBlock(i); for (i = 16; i < 36; i++) { memset(DIR(i), 0xff, 128); memset(DIR(i) + 4, 0, 4); DIR(i)[127] = 0; sum(DIR(i)); } memcpy(DIR(63), s_card, 128); }
static void cardSave(int pos, int n) { int h = p_open(s_cardPath, 2), r; if (h < 0) { h = p_open(s_cardPath, 1); pos = 0; n = sizeof s_card; } if (h < 0) { hle_log("memory card file cannot be written: %s\n", s_cardPath); return; }
	r = p_write(h, pos, s_card + pos, n); p_close(h); if (r != n) hle_log("memory card file: write failed\n"); }
static void cardLoad(void) { int h = p_open(s_cardPath, 0); if (h >= 0 && p_read(h, 0, s_card, sizeof s_card) == (int)sizeof s_card) s_cardOk = 1; else cardFormat(); if (h >= 0) p_close(h); s_cardOk = 1; }
static int match(const char *p, const char *n) { for (; *p; p++, n++) { if (*p == '*') { p++; do if (match(p, n)) return 1; while (*n++); return 0; } if (*p == '?' ? !*n : *p != *n) return 0; } return !*n; }
static int cardFind(const char *n) { int i; for (i = 1; i < 16; i++) if (DIR(i)[0] == 0x51 && !hle_strncmp((char *)DIR(i) + 10, n, 20)) return i; return 0; }
/* A command is under way for a few pictures; MemCardSync says once that it has finished (1), and -1 when there is none */
static struct { int cmd, res, due, fresh; } s_mc = { 0, 0, 0, 1 };
static int mcGo(int cmd, int res, int blanks) { s_mc.cmd = cmd; s_mc.res = res; s_mc.due = s_vb + blanks; return 1; }
static int cardBad(int ch) { return ch >> 4 ? 1 : s_card[0] != 'M' || s_card[1] != 'C' ? 4 : 0; }
void MemCardInit(int v) {} void MemCardEnd(void) {} void MemCardStart(void) {} void MemCardStop(void) {}
int MemCardExist(int ch) { return mcGo(1, ch >> 4 ? 1 : s_mc.fresh ? 3 : 0, 2); }
int MemCardAccept(int ch) { s_mc.fresh = 0; return mcGo(2, cardBad(ch), 2); }
int MemCardSync(int mode, int *cmd, int *res) { hle_poll(); if (!s_mc.cmd) return -1; if (mode == 0) while (s_vb < s_mc.due) hle_wait(); if (s_vb < s_mc.due) return 0; if (cmd) *cmd = s_mc.cmd; if (res) *res = s_mc.res; s_mc.cmd = 0; return 1; }
static int cardIo(int b, u8 *p, int o, int n, int wr) { if (o + n > (int)RD32(DIR(b) + 4)) return 0; while (n > 0) { int c = b, k = o >> 13, i = o & 8191, m = 8192 - i; while (k-- > 0 && c >= 1 && c < 16) c = DIR(c)[8] + 1; if (c < 1 || c > 15) return 0; if (m > n) m = n;
		if (wr) { memcpy(s_card + c * 8192 + i, p, m); cardSave(c * 8192 + i, m); } else memcpy(p, s_card + c * 8192 + i, m); p += m; o += m; n -= m; } return 1; }
int MemCardReadFile(int ch, const char *f, u8 *a, int o, int n) { int r = cardBad(ch), b; if (!r) { b = cardFind(f); if (!b) r = 5; else if (!cardIo(b, a, o, n, 0)) r = 2; } return mcGo(3, r, 8); }
int MemCardWriteFile(int ch, const char *f, u8 *a, int o, int n) { int r = cardBad(ch), b; if (!r) { b = cardFind(f); if (!b) r = 5; else if (!cardIo(b, a, o, n, 1)) r = 2; } return mcGo(4, r, 20); }
int MemCardCreateFile(int ch, const char *n, int want) { int r = cardBad(ch), fr = 0, prev = 0, i; if (r) return r; if (cardFind(n)) return 6; if (want < 1) want = 1; for (i = 1; i < 16; i++) if ((DIR(i)[0] & 0xf0) == 0xa0) fr++; if (fr < want) return 7;
	for (i = 1, fr = 0; fr < want; i++) if ((DIR(i)[0] & 0xf0) == 0xa0) { u8 *d = DIR(i); memset(d, 0, 128); d[0] = fr == 0 ? 0x51 : fr == want - 1 ? 0x53 : 0x52; d[8] = d[9] = 0xff; if (!fr) { int k; wr32(d + 4, want * 8192); for (k = 0; k < 20 && n[k]; k++) d[10 + k] = n[k]; } else { DIR(prev)[8] = i - 1; DIR(prev)[9] = 0; sum(DIR(prev)); } sum(d); prev = i; fr++; }
	cardSave(0, 2048); return 0; }
int MemCardDeleteFile(int ch, const char *n) { int r = cardBad(ch), b, k; if (r) return r; b = cardFind(n); if (!b) return 5; for (k = 0; k < 15 && b >= 1 && b < 16; k++) { int nx = DIR(b)[9] == 0xff ? 0 : DIR(b)[8] + 1; freeBlock(b); b = nx; } cardSave(0, 2048); return 0; }
int MemCardFormat(int ch) { if (ch >> 4) return 1; cardFormat(); cardSave(0, sizeof s_card); return 0; }
int MemCardUnformat(int ch) { if (ch >> 4) return 1; memset(s_card, 0, sizeof s_card); cardSave(0, sizeof s_card); return 0; }
int MemCardGetDirentry(int ch, const char *pat, struct DIRENTRY *e, int *files, int ofs, int max) { int r = cardBad(ch), i, n = 0; if (files) *files = 0; if (r) return r;
	for (i = 1; i < 16; i++) { u8 *d = DIR(i); if (d[0] != 0x51 || !match(pat, (char *)d + 10)) continue; if (n >= ofs && n < ofs + max) { memset(e, 0, sizeof *e); memcpy(e->name, d + 10, 20); e->attr = 0x50; e->size = RD32(d + 4); e->head = i; e++; } n++; } if (files) *files = n; return 0; }
int hle_rename(const char *a, const char *c) { int b, k; while (*a && *a++ != ':') ; while (*c && *c++ != ':') ; b = cardFind(a); if (!b || !*c || cardFind(c)) return 0; memset(DIR(b) + 10, 0, 21); for (k = 0; k < 20 && c[k]; k++) DIR(b)[10 + k] = c[k]; sum(DIR(b)); cardSave(0, 2048); return 1; }
/* PocketStation: there is none. The question what kind of card it is gets "an ordinary one" */
static int s_mcx, s_mcxRes; void McxStartCom(void) {} void McxStopCom(void) {} static int mcx(int ch, int f) { s_mcx = f; s_mcxRes = ch >> 4 ? 1 : 2; return 1; } int McxSync(int m, int *cmd, int *res) { hle_poll(); if (!s_mcx) return -1; if (cmd) *cmd = s_mcx; if (res) *res = s_mcxRes; s_mcx = 0; return 1; }
#define MX(n, k) int Mcx##n(int ch) { return mcx(ch, k); }
MX(GetApl, 1) MX(ExecApl, 2) MX(GetTime, 3) MX(GetMem, 4) MX(SetMem, 5) MX(ShowTrans, 6) MX(HideTrans, 7) MX(CurrCtrl, 8) MX(SetLED, 9) MX(GetSerial, 10) MX(ExecFlag, 11) MX(AllInfo, 12) MX(FlashAcs, 13) MX(ReadDev, 14) MX(WriteDev, 15) MX(CardType, 19)
/* the console's font has only Japanese characters */
u16 *Krom2RawAdd2(int code) { static u16 blank[16]; return blank; }

/* ---- disc drive ---- */
typedef struct { u8 minute, second, sector, track; } Loc; 
#define BCD(v) ((v) / 10 << 4 | (v) % 10)
#define UNB(v) (((v) >> 4) * 10 + ((v) & 15))
static NOSAVED int s_disc = -1; static NOSAVE int s_discSec;
/* Music and films are read 16 sectors at a time, and the next 16 already while the game goes on: waiting for the card takes 5-10 ms, nine times a second. s_ra[0] the ones in use, s_ra[1] the next */
#define RAN 16
static NOSAVE u8 s_raB[2][RAN][2352]; static NOSAVED struct { int at, n; } s_ra = { -1, 0 }; static NOSAVE int s_raCur; static NOSAVED int s_raNext = -1;            /* s_raNext: first sector on its way */
int s_dropped; static void ovl_loaded(int lba, u8 *to);
/* The Indonesian disc (Beruanglaut) has the same A_FILE, but in 32 pieces that lie apart, with a table of its own in BERUANGLAUT.HDT. The game is shown an undivided A_FILE.BIN from sector VBIN on
   and its A_FILE.HDT in the sector before that. disc_at: where a sector really lies; run: how many follow it there */
#define VBIN 200000
extern int s_afile; static NOSAVE u32 s_member[36]; static NOSAVED int s_indo; static NOSAVE int s_piece[32], s_hdt;
static int disc_at(int lba, int *run) { int i, s = lba - VBIN; *run = 1 << 20; if (!s_indo || s < -1) return lba; if (s == -1) { *run = 1; return s_hdt; }
	for (i = 0; i < 32; i++) if (s < (int)(s_member[i + 1] >> 11)) { *run = (int)(s_member[i + 1] >> 11) - s; return s_piece[i] + s - (int)(s_member[i] >> 11); } return -1; }
int disc_read(int lba, u8 *raw) { int run, was = lba; lba = disc_at(lba, &run); if (lba < 0 || lba >= s_discSec) return 0;
	if (s_ra.at < 0 || lba < s_ra.at || lba >= s_ra.at + s_ra.n) { int seq = s_ra.at >= 0 && lba == s_ra.at + s_ra.n, n; 
		if (s_raNext >= 0) { n = p_read_wait() / 2352; if (s_raNext == lba && n > 0) { s_raCur ^= 1; s_ra.n = n; } else s_raNext = -1; }
		if (s_raNext < 0) { n = p_read(s_disc, lba * 2352, s_raB[s_raCur], (seq ? RAN : 4) * 2352) / 2352; s_ra.n = n; if (n <= 0) { s_ra.at = -1; return 0; } }
		s_ra.at = lba; s_raNext = -1; if (seq && lba + s_ra.n < s_discSec) { s_raNext = lba + s_ra.n; p_read_start(s_disc, s_raNext * 2352, s_raB[s_raCur ^ 1], RAN * 2352); } }
	memcpy(raw, s_raB[s_raCur][lba - s_ra.at], 2352); if (s_indo && was == VBIN - 1) memcpy(raw + 24, s_member, 33 * 4); return 1; }
static struct { int mode, ff, fc, set, lba, reading, last; u64 t0; int n; u8 sec[2352]; int xa; u32 began; } cd;
/* a file: 16 sectors at a time in the background */
static struct { int lba, left, start; u8 *to, *base; } s_rd; static NOSAVED int s_rdN; static NOSAVE u8 s_rdB[RAN][2352]; static int s_dead;
static void raStop(void) { if (s_raNext >= 0) { p_read_wait(); s_raNext = -1; } s_ra.at = -1; }
static void rdGo(void) { int run, at = disc_at(s_rd.lba, &run), n = s_rd.left < RAN ? s_rd.left : RAN; if (n > run) n = run; s_rdN = n; p_read_start(s_disc, (at < 0 ? s_discSec : at) * 2352, s_rdB, n * 2352); }
static void rdStop(void) { if (s_rd.left) { p_read_wait(); s_rd.left = 0; } }
static int rd_poll(void) { int i, n = s_rdN; if (!s_rd.left || !p_read_ready()) return 0;
	if (p_read_wait() < n * 2352) { hle_log("disc: read error at %d\n", s_rd.lba); s_rd.left = 0; s_dead = 1; return 1; }
	for (i = 0; i < n; i++) memcpy(s_rd.to + i * 2048, s_rdB[i] + 24, 2048); if (s_indo && s_rd.lba == VBIN - 1) memcpy(s_rd.to, s_member, 33 * 4); s_rd.to += n * 2048; s_rd.lba += n; s_rd.left -= n; if (s_rd.left) rdGo(); else ovl_loaded(s_rd.start, s_rd.base); return 1; }
Loc *CdIntToPos(int i, Loc *p) { i += 150; p->sector = BCD(i % 75); i /= 75; p->second = BCD(i % 60); p->minute = BCD(i / 60); return p; }
int CdPosToInt(Loc *p) { return (UNB(p->minute) * 60 + UNB(p->second)) * 75 + UNB(p->sector) - 150; }
static void cd_stopread(void) { cd.reading = 0; if (cd.xa) { cd.xa = 0; xa_stop(); } }
int CdLastCom(void) { return cd.last; } void CdFlush(void) {} int CdReadBreak(void) { rdStop(); return 1; }
int CdInit(void) { cd_stopread(); rdStop(); return 1; }
int CdReset(int m) { cd_stopread(); rdStop(); return 1; }
int CdMix(u8 *v) { return 1; }
/* a file by its name, \\DIR\\NAME;1 */
static int isoFind(int lba, int size, const char *n, int len, u32 *at, u32 *sz) { static NOSAVE u8 s[2352]; int o, i; for (; size > 0; size -= 2048, lba++) { if (!disc_read(lba, s)) return 0; for (o = 24; o < 24 + 2048 && s[o]; o += s[o]) { const u8 *d = s + o; if (d[32] != len) continue; for (i = 0; i < len && d[33 + i] == (u8)n[i]; i++) ; if (i == len) { *at = RD32(d + 2); *sz = RD32(d + 10); return d[25] & 2 ? 2 : 1; } } } return 0; }
static int isoPath(const char *n, u32 *at, u32 *sz) { static NOSAVE u8 s[2352]; if (!disc_read(16, s)) return 0; *at = RD32(s + 24 + 158); *sz = RD32(s + 24 + 166); while (*n) { int l = 0, r; if (*n == '\\') { n++; continue; } while (n[l] && n[l] != '\\') l++; r = isoFind(*at, *sz, n, l, at, sz); if (!r) return 0; n += l; } return 1; }
typedef struct { Loc pos; u32 size; char name[16]; } CdFile;
void *CdSearchFile(CdFile *f, const char *n) { u32 a, z; const char *b = n; if (s_indo && !memcmp(n, "\\A_FILE.", 8)) { a = n[8] == 'B' ? VBIN : VBIN - 1; z = n[8] == 'B' ? s_member[32] : 33 * 4; } else if (!isoPath(n, &a, &z)) { hle_log("disc: no file %s\n", n); return 0; } CdIntToPos(a, &f->pos); f->size = z; for (; *n; n++) if (*n == '\\') b = n + 1; hle_strncpy(f->name, b, 16); return f; }
static int cd_stat(void) { return 2 | (cd.reading ? 0x20 : 0); }
static void cd_go(void) { rdStop(); cd_stopread(); cd.lba = cd.set; cd.reading = 1; cd.t0 = now(); cd.n = 0; cd.began = s_polls; }
static void cd_res(u8 *r) { memset(r, 0, 8); r[0] = cd_stat(); if (cd.last == 0x11) { Loc l; CdIntToPos(cd.lba, &l); r[0] = 2; r[1] = 1; r[5] = l.minute; r[6] = l.second; r[7] = l.sector; } }
int CdControl(int com, u8 *p, u8 *res) { com &= 255; if (com != 1) cd.last = com; if (p && (com == 2 || com == 6 || com == 0x1b || com == 0x15 || com == 0x16)) cd.set = CdPosToInt((Loc *)p);
	switch (com) {
	case 6: case 0x1b: cd_go(); break;
	case 7: case 8: case 9: case 0x15: case 0x16: cd_stopread(); break;
	case 0x0d: cd.ff = p[0]; cd.fc = p[1]; break;
	case 0x0e: cd.mode = p[0]; break;
	case 1: case 2: case 0xb: case 0xc: case 0x11: break;
	default: hle_log("cd: command %x\n", com); }
	if (res) cd_res(res); return 1; }
int CdControlF(int com, u8 *p) { return CdControl(com, p, 0); }
int CdControlB(int com, u8 *p, u8 *res) { return CdControl(com, p, res); }
int CdSync(int m, u8 *res) { hle_poll(); if (res) cd_res(res); return 2; }
int CdRead(int n, u8 *to, int mode) { if (n <= 0) return 0; cd_stopread(); rdStop(); raStop(); s_dead = 0; s_rd.start = s_rd.lba = cd.set; s_rd.left = n; s_rd.to = s_rd.base = to; rdGo(); return 1; }
int CdReadSync(int m, u8 *res) { do hle_poll(); while (m == 0 && s_rd.left && (hle_wait(), 1)); if (res) res[0] = 2; return s_dead ? -1 : s_rd.left; }
int CdRead2(int mode) { cd.mode = mode; cd_go(); return 1; }

/* one sector of a running stream at the drive's speed (music up to half a second early: the sound buffer takes it) */
static u64 cd_due(void) { int per = cd.mode & 0x80 ? 6667 : 13333; u64 t = cd.t0 + (u64)cd.n * per; return t > 400000 ? t - 400000 : 0; }
static unsigned cd_wait(u64 n) { u64 d; if (s_rd.left) return p_read_ready() ? 0 : 1000; if (!cd.reading) return ~0u; d = cd_due(); return d <= n ? 0 : (unsigned)(d - n); }
static int cd_poll(void) { if (rd_poll()) return 1; if (!cd.reading || cd.began == s_polls) return 0; { u64 n = now(), d = cd_due(); if (n < d) return 0; }
	if (!disc_read(cd.lba, cd.sec)) { cd_stopread(); hle_log("disc: end of stream at %d\n", cd.lba); return 1; }
	cd.lba++; cd.n++;
	if ((cd.sec[18] & 0x44) == 0x44) { if (!(cd.mode & 8) || (cd.sec[16] == cd.ff && cd.sec[17] == cd.fc)) { if (!cd.xa) { cd.xa = 1; xa_start(0); } xa_sector(cd.sec); } return 1; }
	return 1; }

/* ---- programs from the disc: title, farm, minigames, save screen ... Their code is in here; when the game has read the file, the variables get their first values again ---- */
#include "ovl.h"
extern int game_main(void); NOSAVED int s_afile = -1;     /* first sector of A_FILE.BIN, where its parts begin */
static struct { int cur; u8 *copy; } s_slot[2] = { { -1 }, { -1 } }; static NOSAVE u8 s_copies[OVL_MAX0 + OVL_MAX1 + 64] __attribute__((aligned(16)));
int hle_program_is_farm(void); const char *hle_program(int k) { return s_slot[k].cur < 0 ? "-" : s_ovl[s_slot[k].cur].name; }
static void activate(int i) { int k = s_ovl[i].slot, o = s_slot[k].cur; s_slot[k].copy = s_copies + (k ? (OVL_MAX0 + 15) & ~15 : 0);
	if (o >= 0) memcpy(s_ovl[o].d0, s_slot[k].copy, s_ovl[o].d1 - s_ovl[o].d0); memcpy(s_slot[k].copy, s_ovl[i].d0, s_ovl[i].d1 - s_ovl[i].d0); memset(s_ovl[i].b0, 0, s_ovl[i].b1 - s_ovl[i].b0); s_slot[k].cur = i;
	hle_log("program %s\n", s_ovl[i].name); }
static void ovl_loaded(int lba, u8 *to) { int i; for (i = 0; i < OVL_N; i++) if (s_afile + (int)(s_member[s_ovl[i].file] >> 11) == lba) { activate(i); return; } }
static NOSAVE void *s_jmp[32]; int hle_setjmp(void **); void hle_longjmp(void **, int);
#ifdef __arm__
__asm__(".text\n.arm\n.align 2\n.global hle_setjmp\n.type hle_setjmp,%function\nhle_setjmp:\n stmia r0, {r4-r11, sp, lr}\n mov r0, #0\n bx lr\n"
	".global hle_longjmp\n.type hle_longjmp,%function\nhle_longjmp:\n ldmia r0, {r4-r11, sp, lr}\n mov r0, r1\n bx lr\n");
#endif
void hle_quit(void) { hle_longjmp(s_jmp, 2); }
/* ---- the texts of the Indonesian disc. The dialogues lie in A_FILE, at the same places as the English ones. The 354 texts inside the program (text_bank: menus, dishes, wares) are read from the disc's own bank behind one of the pieces:
   "MSYS", 2, 406, ...; it comes in pieces of 6 KB, each with 4 bytes before it and a sector to skip after it. Joined: at 0x674 the places of 406 texts, in half words from 0x9a4 on. The first 12 are seasons and days, then come ours in our order. The .sisx itself holds no translation ---- */
#define TRN 354
#define TRB 0x9a4
extern unsigned short text_bank[]; static NOSAVE u16 s_trText[0x8000 / 2], s_trMine[68], s_trOf[0x3460 / 2]; static NOSAVED int s_trOn; const void *g_mineText;
static int trLoad(void) { static const u8 mark[12] = { 255, 255, 255, 255, 0x4d, 0x53, 0x59, 0x53, 2, 0, 0x96, 1 }; u8 *d = (u8 *)s_trText; int i, k, n, at = 0, sz = sizeof s_trText;
	for (i = 0; i < 32 && !at; i++) { k = s_piece[i] + (int)((s_member[i + 1] - s_member[i]) >> 11); if (disc_read(k, cd.sec) && !memcmp(cd.sec + 24, mark, 12)) at = k; }
	if (!at) { hle_log("translation: no text bank on this disc\n"); return 0; } for (i = k = 0; i < 16; i++) { int cut = i & 3 ? 0 : 4; if ((i & 3) == 3) continue; if (!disc_read(at + i, cd.sec)) return 0; memcpy(d + k, cd.sec + 24 + cut, 2048 - cut); k += 2048 - cut; } sz = k & ~1;
	for (i = 0; i < 0x3460 / 2; i++) s_trOf[i] = 0; for (i = n = 0, k = 0; i < 0x3460 / 2; i++) if (text_bank[i] == 0xffff) { int o, e; if (n < TRN) { o = TRB / 2 + s_trText[0x674 / 2 + n + 12]; for (e = o; e < sz / 2 && s_trText[e] != 0xffff; e++) ; if (e >= sz / 2) { hle_log("translation: text %d is broken\n", n); return 0; } s_trOf[k] = o; } n++; k = i + 1; }
	if (n != TRN) { hle_log("translation: %d texts instead of %d\n", n, TRN); return 0; }
	{ static NOSAVE u8 b[2 * 2048]; u32 o = s_member[11] + 0x6ae14; for (i = 0; i < 2; i++) { if (!disc_read(VBIN + (int)(o >> 11) + i, cd.sec)) return 0; memcpy(b + i * 2048, cd.sec + 24, 2048); } memcpy(s_trMine, b + (o & 2047), sizeof s_trMine);
	  for (k = 26; k < 68 && s_trMine[k] != 0xffff; k++) ; g_mineText = s_trMine[25] == 0xffff && k < 68 ? s_trMine : 0; if (!g_mineText) hle_log("translation: mine texts not found\n"); }
	hle_log("translation: Indonesian texts loaded from the disc\n"); return 1; }
const u16 *hle_tr(const void *p) { u32 i = ((u32)p - (u32)text_bank) >> 1; return s_trOn && i < 0x3460 / 2 && s_trOf[i] ? s_trText + s_trOf[i] : (const u16 *)p; }
const u16 *hle_trMine(const u16 *own) { return s_trOn && s_trMine[25] == 0xffff && g_mineText ? s_trMine : own; }
int hle_language(void) { return s_trOn; }
const u16 *hle_trWeekday(int d, const u16 *own) { return s_trOn && d >= 0 && d < 7 ? s_trText + TRB / 2 + s_trText[0x674 / 2 + 5 + d] : own; }      /* three letters, from Sunday on */
static int indoOpen(void) { u32 a, z; int i; const u8 *h = cd.sec + 24; s_trOn = 0; if (!isoPath("\\BERUANGLAUT.HDT;1", &a, &z) || !disc_read(a, cd.sec) || memcmp(h, "BTNXLS01", 8) || RD32(h + 16) != 32) return 0; s_hdt = a;
	for (i = 0; i < 32; i++) s_member[i] = RD32(h + 64 + i * 16); s_member[32] = RD32(h + 24); if (!disc_read(a + 1, cd.sec)) return 0;
	for (i = 0; i < 32; i++) { const u8 *e = h + i * 24; if ((u32)RD32(e) != s_member[i] || (u32)RD32(e + 4) != s_member[i + 1] - s_member[i]) { hle_log("translation: unknown layout of the disc\n"); return 0; } s_piece[i] = RD32(e + 8); }
	s_indo = 1; s_trOn = trLoad(); return 1; }
static int run1(const char *disc, const char *carddir) { char *c = s_cardPath;
	s_disc = p_open(disc, 0); if (s_disc < 0) { hle_log("disc image missing: %s\n", disc); return 1; } s_discSec = p_size(s_disc) / 2352; if (s_discSec < 1000) { hle_log("disc image too small\n"); return 2; }
	if (!disc_read(16, cd.sec) || memcmp(cd.sec + 25, "CD001", 5)) { hle_log("not a disc image with 2352 byte sectors\n"); return 3; }
	{ u32 a, z; if (!isoPath("\\SLUS_011.15;1", &a, &z)) { hle_log("not the USA version (SLUS-01115)\n"); return 4; }
	  s_indo = 0; if (indoOpen()) s_afile = VBIN; else {
	  if (!isoPath("\\A_FILE.HDT;1", &a, &z) || !disc_read(a, cd.sec)) { hle_log("A_FILE missing\n"); return 5; } memcpy(s_member, cd.sec + 24, 33 * 4); if (!isoPath("\\A_FILE.BIN;1", &a, &z)) { hle_log("A_FILE missing\n"); return 5; } s_afile = a; } }
	{ int i; for (i = 0; i < 255 && carddir[i]; i++) g_dir[i] = carddir[i]; } while (*carddir) *c++ = *carddir++; hle_strcpy(c, "/card1.mcr"); cardLoad(); gte_start(); gpu_init(); spu_init();
	if (hle_setjmp(s_jmp)) { hle_log("end\n"); xa_stop(); rdStop(); raStop(); p_close(s_disc); return 0; }
	game_main(); hle_log("main returned\n"); hle_quit(); return 0; }
/* one or more files, with | between them: the first that is this game */
static int run(const char *disc, const char *carddir) { static NOSAVE char n[300]; int e = 1; while (*disc) { int k = 0; while (*disc && *disc != '|') { if (k < 299) n[k++] = *disc; disc++; } n[k] = 0; if (*disc) disc++; e = run1(n, carddir); if (e < 2 || e > 5) return e; p_close(s_disc); } return e; }
const char *hle_where(int k) { return hle_program(k); }                    /* for log.txt and crash.txt: the parts of the program in the two places */
/* Frame Skip: the game makes a picture every second blank. When it is a whole picture behind, the next one is not drawn, never two in a row (tools/patches.py, main_draw_ots): the game keeps its speed */
NOSAVED int g_optSkip = 1; int g_steps, g_skipped; static int s_skNow;
int hle_skip(void) { hle_poll(); g_steps++; s_skNow = g_optSkip && !s_skNow && s_vb - s_seen >= 3; g_skipped += s_skNow; return s_skNow; }
/* the world is drawn small only if nothing lies behind it that is drawn at full size; after the last list: the time of the whole picture */
void gpu_pace(int busy, int room); void gpu_low(int on); extern int g_lowWorld;
int hle_empty(const u32 *p, int n) { while (n--) if (p[n] >> 24) return 0; return 1; }
void hle_world(int on) { g_lowWorld = 1; gpu_low(on); }
int hle_program_is_farm(void) { const char *f = "FARM"; int k; for (k = 0; k < 2; k++) { const char *n = hle_program(k); int i = 0; while (n[i] && n[i] == f[i]) i++; if (n[i] == f[i]) return 1; } return 0; }
void hle_drawn(void) { if (s_workAt) gpu_pace((int)(now() - s_workAt), 2 * VB_US); }
/* ---- save states, see state.c ---- */

void hle_idle(void) { while (s_rd.left) if (!rd_poll()) plat_sleep_us(1000); raStop(); pad_forget(); }
int hle_cardBusy(void) { return s_mc.cmd != 0; }
void hle_unload(void) { int k; for (k = 0; k < 2; k++) { int o = s_slot[k].cur; if (o >= 0) memcpy(s_ovl[o].d0, s_slot[k].copy, s_ovl[o].d1 - s_ovl[o].d0); s_slot[k].cur = -1; } }
void hle_reload(void) { int k; for (k = 0; k < 2; k++) { int i = s_slot[k].cur; if (i >= 0) memcpy(s_slot[k].copy, s_ovl[i].d0, s_ovl[i].d1 - s_ovl[i].d0); } }
int hle_part(int k, char **a, char **b) { int i = s_slot[k >> 1].cur; if (i < 0) return 0; *a = k & 1 ? s_ovl[i].b0 : s_ovl[i].d0; *b = k & 1 ? s_ovl[i].b1 : s_ovl[i].d1; return 1; }
#ifdef PHONE
extern char st_c0[], st_c1[]; void hle_code(char **a, char **b) { *a = st_c0; *b = st_c1; }
#else
void hle_code(char **a, char **b) { *a = *b = 0; }
#endif
/* display lists may lie on the stack, and their links have only 24 bits: it must lie among our variables */
static NOSAVE u32 s_stack[0x40000 / 4] __attribute__((aligned(16))); static NOSAVE const char *s_a, *s_b; static NOSAVE int s_r;
static __attribute__((used)) void run2(void) { s_r = run(s_a, s_b); }
__attribute__((noinline)) int gt_run(const char *disc, const char *carddir, int z) { u32 *top = s_stack + sizeof s_stack / 4 - 8; s_a = disc; s_b = carddir; s_stack[0] = 0x51ac4;
#if defined(__arm__)
	__asm__ volatile("mov r4, sp\n mov sp, %0\n bl run2\n mov sp, r4" : : "r"(top) : "r0", "r1", "r2", "r3", "r4", "r12", "lr", "cc", "memory");
#else
	__asm__ volatile("mov %%esp, %%ebx\n mov %0, %%esp\n call run2\n mov %%ebx, %%esp" : : "r"(top) : "eax", "ebx", "ecx", "edx", "cc", "memory");
#endif
	if (s_stack[0] != 0x51ac4) hle_log("stack too small\n"); return s_r; }
/* where the stack is and the first and last address of our variables: display list links hold 24 bits, so all must lie in the same 16 MB */
void hle_stack(unsigned *low, unsigned *top, unsigned *first, unsigned *end) { int i; u32 a = (u32)g_ram, e = a + 0x200000; *low = (u32)s_stack; *top = *low + sizeof s_stack; if (*top > e) e = *top; if (*low < a) a = *low;
	for (i = 0; i < OVL_N; i++) { if ((u32)s_ovl[i].b1 > e) e = (u32)s_ovl[i].b1; if ((u32)s_ovl[i].d1 > e) e = (u32)s_ovl[i].d1; if ((u32)s_ovl[i].d0 < a) a = (u32)s_ovl[i].d0; } *first = a; *end = e; }
#ifdef PHONE
int printf(const char *f, ...) { return 0; }                         /* only the console library's own warnings come here */
#endif
