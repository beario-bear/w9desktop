/* main.c - Archaic: the page on the screen, the mouse and the keys.
 *
 *	archaic [=WxH+X+Y] [-a] [-c n] [-f fmt] [-t] [-v] [-o file]
 *		[-s script] [-r n] [-u] [-n] [--version] [--help] [url]
 *
 * url		WRP's address: host:port or http://host:port/
 *		(default $WRP, else DEFURL)
 * =WxH+X+Y	window size and place (or -g WxH+X+Y)
 * -a		show WRP's M, T and C menus (mode, picture type, colors)
 * -c n		start with pictures of n colors (2 to 256), not as many
 *		as the display shows (g_colors; 216 for a colormap of
 *		256; WRP's own, 216n by default, for millions). With -t:
 *		as if the display showed n
 * -f fmt	gif: ask WRP for GIFs only. abm (as without -f): WRP may
 *		send its black and white pictures as ABM (see pic.c). To
 *		compare the two on a computer
 * -t		test: no window; print the page and its pictures
 * -v		status messages to stderr too
 * -o file	at the end, write the first picture: PBM, or PPM if it
 *		has colors
 * -s script	act out a script, then quit: characters are keys, ~ is
 *		Return, @x,y; is a click, % waits 2 seconds. A load that a
 *		key or click starts ends before the script goes on (so do
 *		the slices of the tall picture that a scroll needs).
 * -r n		keys typed straight into the page: WRP's picture again
 *		after n seconds with no keys (default RDEF), 0 never
 *		(refresh). Not where the display has no clock
 * -u		update: ask WRP for a newer Archaic and install it (see
 *		update.c), then quit. No window
 * -n		no updates. Without it, Archaic asks WRP once a run, when
 *		WRP's first page is here (not with -t or -s)
 * --version	print the version (and the system, see SYSID), then quit
 * --help	print all the options, short (showhelp), then quit
 *
 * Keys: Tab next field, Return sends the form, Backspace, Ctrl-U clears
 * the field, Esc stops a load. Space and b scroll a window when no field
 * has the keyboard, so does the right mouse button. The displays send
 * E_SCROLL for the wheel, the arrows, Page Up and Page Down, and for the
 * system's scroll bar (g_sbar). Where the system has none, Archaic draws
 * its own (drawbar). Ctrl-Q quits.
 *
 * Keys straight to the web page: a WRP with kb in its form (what has
 * the keyboard on the page) takes keys at /keys, as they are typed, with
 * no new picture. Then K, Bs and Rt are hidden, and the keys that no
 * field of Archaic's takes go to the page (pagekey): letters, Backspace,
 * Tab in groups to /keys (sendkeys), Return with WRP's form for the new
 * picture. The status line shows the box's text (a password as stars).
 * Space and b scroll while no box on the page has the keyboard. After a
 * load, the keys go to the page, not to the address box. After -r
 * seconds with no keys, the picture comes again (refresh). A bar beside
 * the box's text counts the seconds down.
 *
 * With an older WRP, WRP's K field: its text goes to the web page as keys
 * when the form is sent. WRP's Bs and Rt buttons (Backspace, Return) send
 * that key to the page; with text in K, Archaic sends the text and then
 * the key, as keys (WRP alone would send only the button's key). WRP's
 * url field has a clear button (x) at its right end. While Archaic loads
 * what the user asked for, a spinner turns at the left end of the status
 * line.
 *
 * WRP's errors: WRP answers with a page that has its form. An answer
 * from it with no form is an error, like "Unable to find map" (WRP made
 * a new picture since, and forgot the map of the old one). WRP's page
 * then stays, with the error on the status line, so its buttons (back)
 * still work. After a click on an old picture, Archaic gets WRP's new
 * one at once (St). While WRP's next page comes, a click on the old
 * picture does nothing: its map is about to go.
 *
 * A new window width: once the size has stayed the same for 0.4 s,
 * Archaic sends WRP's form with St and the new width, so WRP makes the
 * picture again, as wide as the window (St: the page is not loaded
 * again). The frame keeps its place on the page, in proportion.
 *
 * WRP's form: Archaic sets WRP's settings itself and does not show them.
 * W and H: the picture fills the window. M, T: ISMAP, GIF (with -a, the
 * menus for M, T and C are shown and used). C, the colors: on a display
 * that shows colors, WRP's C menu stays, set to the display's colors (or
 * the nearest it has, or to -c's); a new choice there sends the form at
 * once, with St, so that WRP takes the picture again in those colors.
 * On a black and white display, C is hidden: 2, or -c's. D (what WRP
 * dithers in a black and white picture: all, only photos, or nothing; a
 * WRP of November 2026 has it) stays too, and a new choice there also
 * sends the form at once. SL=1: a WRP that knows it sends a picture of
 * the whole page (the tall picture, below), and leaves out its Up and Dn
 * buttons. WRP's buttons (Bk, St, Re, Up,
 * Dn, Bs, Rt) are drawn as pictures: see icons[].
 */
#include "archaic.h"
#include "candle.h"

#ifdef NOPROTO
char *getenv();
void free();
#else
#include <stdlib.h>
#endif

#define M 4		/* margin */
#define PAD 2		/* inside fields, buttons and menus */
#define BPAD 5		/* left and right inside buttons */

int stop;		/* end the load that is running */
char ident[] = IDENT;	/* "@(#)Archaic 0.10": VERSION is in it */

static Image imgs[MAXIMG];
static int nimgs;
static char base[MAXURL];	/* this page's URL */
static int winw, winh;		/* the window */
static int vieww, viewh;	/* its page part: less the scroll bar, the status line */
static int lgx = -1, lgy;	/* Archaic's logo, right of WRP's form (-1: none) */
static int fh, fb, cw;		/* font height, baseline, width of "0" */
static int doch, top;		/* page height, how far scrolled */

/* The tall picture: WRP's picture of a whole page (sl=1), higher than
 * the window. Its item is a frame under WRP's form, tallh high, that
 * shows the page from row oy down; only the frame scrolls. The picture
 * comes in slices as high as the frame: page rows sbase + k * ssize up
 * to the next slice. Archaic keeps NSLICE of them: the ones in the
 * frame, and the next one below and above, which it gets while the user
 * reads (slicework). */
#define NSLICE 4
typedef struct slice {
	Image im;
	long y0;		/* the page row of its first row */
	int state;		/* 0 empty, 1 loading, 2 here */
} Slice;
static Slice slices[NSLICE];
static int tall = -1;		/* its item, or -1 */
static int tallh;		/* the frame's height */
static long oy;			/* the page row at the top of the frame */
static long sbase, ssize;	/* where the slices start, how high */
static int sdir = 1;		/* the last scroll: 1 down, -1 up */
static int sstop;		/* Esc or an error: no slices until a scroll */
static int quiet;		/* getting a slice the user did not ask for */
static int rbar;		/* REMOTE: the display draws the progress bar */
static char surl[MAXURL];	/* a slice's address */
static char spage[MAXURL];	/* the address WRP showed before */
static char ssave[200];		/* the status line before a slice */
static int pinfo;		/* the status line is a page's last line, a
				 * slice's line or the test's result: the
				 * next slice's line takes its place */

/* Archaic's own scroll bar, for systems that have none (g_bar), in the
 * style of the Atari ST's GEM: at the right of the page part, an arrow
 * box at each end, between them a dotted shaft with a white elevator.
 * The elevator's length shows how much of the page is in the window,
 * its place where. An arrow scrolls a quarter of the window, a click in
 * the shaft a window; held down, they repeat. The elevator is dragged. */
#define SBW 17			/* the bar's width: a line and 16 pixels */
#define SBH 16			/* an arrow box's height, less its line */
#define B_UP 1			/* the parts of the bar */
#define B_DN 2
#define B_PGUP 3
#define B_PGDN 4
#define B_DRAG 5
#define AW 11			/* the arrow */
#define AH 11
static char *arrow[] = {
	".....#.....",
	"....#.#....",
	"...#...#...",
	"..#.....#..",
	".#.......#.",
	"####...####",
	"...#...#...",
	"...#...#...",
	"...#...#...",
	"...#...#...",
	"...#####..."
};
static int bar;			/* Archaic draws the scroll bar */
static int bpart;		/* the part held down, or 0 */
static int bticks;		/* waits of 1/10 s since it was pressed */
static int bpx, bpy;		/* the pointer while it is held */
static int by0, bgrab;		/* B_DRAG: the row pressed, its row in the elevator */
static long bpos0;		/* B_DRAG: the page's place then */
static long lpos = -1, lmax, lvis;	/* what g_sbar showed last */
static int focus = -1;		/* field with the keyboard */
static int popup = -1;		/* menu with its list open */
static int pressed = -1;	/* button shown pressed */
static int px, py, pw, ph, prow;	/* the open list */
static char sline[200];		/* status line */
static long pgot, plen;		/* its progress bar: pgot of plen bytes, 0 none */
static int pdone;		/* the bar's black part, as drawn */
#define SPW 13			/* the spinner: SPW x SPW, left of the status */
#ifndef REMOTE			/* (REMOTE: the display has it and turns it) */
static int spx[] = { 6, 9, 10, 9, 6, 3, 2, 3 };	/* its 8 dots, clockwise */
static int spy[] = { 2, 3, 6, 9, 10, 9, 6, 3 };
static int spinf;		/* its step, 0 to 7: the dot that leads */
#endif
static int spinon;		/* it turns: a load the user asked for runs */
static char what[60];		/* what is coming: "Page", "Picture 1 of 2" ... */
static int phase;		/* what http_open() does with it (H_), 0 none */
static long tphase, tshown;	/* when the phase began; the second shown */
static long lbytes;		/* the bytes of this page so far */
static char nb[24];
static char msg[200];
static char emsg[200];		/* openerr()'s */
/* the box in the middle of an empty window: Archaic has no page yet, and
 * says what it does with WRP, or why it has no page */
#define NB_CONNECT 1		/* connecting to WRP */
#define NB_WAIT 2		/* WRP makes the page */
#define NB_FAIL 3		/* no page: nbwhy says why */
static int nbox;
static char nbat[80];		/* WRP's address, host:port */
static char nbwhy[100];
static int loading, quit, pending, pendpost, headless, verbose, allset;
static long dcolors;		/* the colors the display shows (g_colors) */
static int ncol;		/* the colors asked of WRP, 2 to 256 */
static int wrpcol;		/* millions of colors, no -c: WRP's own (its -g) */
static int copt;		/* -c's colors, or 0 */
static int cmenu;		/* the display has colors: WRP's C menu is shown */
static char cval[8];		/* the line chosen in C, as 128n, or "" */
static int idepth = 1;		/* the pictures' pixels: 1 or 8 bits */
/* The pictures' types (see pic.c). WRP can send a picture in a type that
 * is fast to decode (ABM; in colors AB8), or in one that is small and
 * slow to decode (ABM3; in colors the GIF, when it is the smaller one).
 * Which of them is on the screen first depends on this computer's CPU
 * and on its line, and Archaic knows neither. So it times its pictures
 * (the ones that are not drawn while they come), from the answer's
 * header until the last row is there, and asks for the kind that is
 * faster here: see choice(). -f sets one type, with no choice. */
#define F_AUTO 0		/* -f: none: Archaic chooses */
#define F_GIF 1			/* only GIFs */
#define F_ABM 2			/* ABM; in colors GIFs (as Archaic 0.11) */
#define F_AB3 3			/* ABM3; in colors GIFs */
#define F_AB8 4			/* AB8, and ABM */
#define F_SMALL 5		/* for each picture, the smallest type */
static int fopt;
static char acc[100];		/* http_accept, as setaccept() makes it */
#define NTRY 2			/* pictures of a kind before it is judged, */
#define NTRYMAX 6		/*  and at most, with a clock too coarse to tell */
#define GAP0 8			/* pictures until the other kind is tried */
#define GAPMAX 256		/*  again: twice as many each time, up to this; */
#define GAPCLEAR 64		/*  at least this when it took 2 times as long */
typedef struct choice {
	int small;		/* Archaic asks for 1: the small kind, 0: the fast one */
	long t[2];		/* ms its pictures took, asked for as [0] fast, [1] small, */
	long r[2];		/*  their bytes in the fast type, */
	int n[2];		/*  and how many they were */
	int trial;		/* 1: the kind asked for is tried, the other is in use */
	int left;		/* pictures until the next trial */
	int gap;		/* how many that was the last time */
} Choice;
static Choice chs[2];		/* [0] black and white, [1] colors */
static int ahead;		/* the picture asked for is not drawn while it
				 * comes (a slice ahead, the test): see askkind() */
/* the two kinds' names for the user: [black and white or colors][kind] */
static char *kindname[2][2] = { { "ABM", "ABM3" }, { "AB8", "GIF or AB8" } };
/* The picture test: at its start Archaic gets a test picture from WRP in
 * each kind, and times them (pictest()). WRP's log gets a note of what
 * the test and the trials do (http_note). */
static int ptest = 3;		/* the test is still to do: tries left */
static int intest, tstop;	/* it runs; a scroll stopped it */
static int wrptest;		/* this WRP has the test: it takes a note alone */
static char pnote[220];		/* the note that waits */
static int notenow;		/* send it after this picture */
static int wrpf[MAXFORM];	/* the form is WRP's */
static int oldpic;		/* WRP's next page comes: the picture shown is old */
static int pclick;		/* the pending load is a click on WRP's picture */
static char *note;		/* the next load's last status line, or 0 */
static int resz;		/* the window's width changed: a new picture comes */
static long rest;		/* g_ms() at that change */
static int pwide;		/* the pending load is that new picture */
static char num[16];
static char pendurl[MAXURL], pendbody[MAXURL];
static char lurl[MAXURL], lbody[MAXURL];
static char *script, *pbm;
static int updon = 3;		/* the update: tries left (-n: 0); see autoupd */
static char wrpu[MAXURL];	/* WRP's address, as Archaic started */
static char *prog;		/* the program, as it was started (argv[0]) */
static long t0;
static char u[MAXURL], q[MAXURL];
static char page[MAXPAGE + 1];
static char stars[MAXVAL];
/* Keys straight to the web page, as they are typed: WRP's form has kb
 * (what has the keyboard on the page), and WRP takes keys at /keys with
 * no new picture. See pagekey. */
#define KMAX 120		/* keys that wait for WRP, at most */
#define F_NONE 0		/* what has the keyboard on the page: nothing */
#define F_TEXT 1		/* a box for text */
#define F_PASS 2		/* a password */
#define F_ANY 3			/* after Tab: WRP says which (as stars meanwhile) */
static int direct;		/* this WRP takes keys as they are typed */
static int pfoc;		/* what has the keyboard on the page: F_ */
static char kbuf[KMAX + 1];	/* keys for the page, not sent yet */
static int kn;
static int kbusy;		/* keys on their way to WRP */
static char kecho[61];		/* the end of the box's text, for the status line */
#define RDEF 3			/* -r: its default */
static int rsec = RDEF;		/* -r: the picture again after rsec s with no keys */
static long klast;		/* g_ms() when the last key went to the page */
static int rdue;		/* keys went to the page since its last picture */
static int prefr;		/* the pending load is that new picture */
static int kwait = -1;		/* the wait bar's blocks (drawwait), -1 none */
static int wx;			/* its place on the status line */
static char empty[] = "";

static int len(s)
char *s;
{
	int n = 0;

	while (s[n])
		++n;
	return n;
}

/* the number at the start of s */
static int atoin(s)
char *s;
{
	int n = 0;

	while (s && *s >= '0' && *s <= '9' && n < 10000)
		n = n * 10 + *s++ - '0';
	return n;
}

static int tw(s, n)
char *s;
int n;
{
	return headless ? n * 6 : g_textw(s, n);
}

/* drawing on the page part of the window: clipped to it */
static void fill(x, y, w, h, c)
int x, y, w, h, c;
{
	if (y < 0) {
		h += y;
		y = 0;
	}
	if (y + h > viewh)
		h = viewh - y;
	if (x + w > vieww)
		w = vieww - x;
	if (w > 0 && h > 0)
		g_fill(x, y, w, h, c);
}

static void inv(x, y, w, h)
int x, y, w, h;
{
	if (y < 0) {
		h += y;
		y = 0;
	}
	if (y + h > viewh)
		h = viewh - y;
	if (x + w > vieww)
		w = vieww - x;
	if (w > 0 && h > 0)
		g_invert(x, y, w, h);
}

/* text: whole lines only, and only the letters left of the scroll bar */
static void text(x, y, s, n)
int x, y, n;
char *s;
{
	if (y < 0 || y + fh > viewh)
		return;
	while (n > 0 && x + tw(s, n) > vieww)
		--n;
	if (n > 0)
		g_text(x, y, s, n, 0);
}

static void box(x, y, w, h)
int x, y, w, h;
{
	fill(x, y, w, 1, 1);
	fill(x, y + h - 1, w, 1, 1);
	fill(x, y, 1, h, 1);
	fill(x + w - 1, y, 1, h, 1);
}

/* Archaic's version, at the right end of the status line */
static char *vers()
{
	static char v[24];

	if (!v[0])
		sprintf(v, "Archaic v%.12s", VERSION);
	return v;
}

/* its width, or 0 where the window is less than 4 times as wide */
static int versw()
{
	char *v = vers();
	int w = tw(v, len(v));

	return w * 4 <= winw ? w : 0;
}

/* the right end of the status line's text and bars: left of the version */
static int sright()
{
	int w = versw();

	return w > 0 ? winw - 3 * M - w : winw - M;
}

/* the progress bar at the right of the status line: its width */
static int pbarw()
{
	return winw / 5 < 100 ? winw / 5 : 100;
}

/* its black part, for an inside w wide */
static int pblack(w)
int w;
{
	long a = pgot, b = plen;

	if (b <= 0 || a <= 0)
		return 0;
	if (a > b)
		a = b;
	while (b > 100000L) {	/* a * w must fit in a long */
		a >>= 4;
		b >>= 4;
	}
	return (int)(a * w / b);
}

/* the bar: all of it, or (all 0) only the black part that changed */
static void drawprog(all)
int all;
{
	int w = pbarw(), x = sright() - w, y = viewh + 3, h = fh - 2, b;

	if (all) {
		g_fill(x, y, w, h, 1);
		g_fill(x + 1, y + 1, w - 2, h - 2, 0);
		pdone = 0;
	}
	b = pblack(w - 4);
	if (b > pdone)
		g_fill(x + 2 + pdone, y + 2, b - pdone, h - 4, 1);
	else if (b < pdone)
		g_fill(x + 2 + b, y + 2, pdone - b, h - 4, 0);
	pdone = b;
}

/* Archaic's logo, in the top right corner: a candle (candle.h, made by
 * tools/candle.c). It is at the right end of the line of WRP's form,
 * which the address box fills up to it (stretch). While the spinner
 * turns, the candle is lit, and its flame moves a frame for each step of
 * the spinner. (REMOTE: lit, and still: each frame would go down the
 * slow line.) */
#define LGW CANW
#define LGH CANH

static void drawlogo()
{
	int y = lgy - top, f = 0;

	if (lgx < 0 || y < 0 || y + LGH > viewh || lgx + LGW > vieww)
		return;
	if (spinon)
#ifdef REMOTE
		f = 1;
#else
		f = 1 + spinf;
#endif
	g_bits(lgx, y, LGW, LGH, candle[f], (LGW + 7) / 8);
}

/* the logo again, as the spinner turns: not over an open list */
static void relogo()
{
	int y = lgy - top;

	if (headless || lgx < 0 || (popup >= 0 && px < lgx + LGW &&
		px + pw > lgx && py < y + LGH && py + ph > y))
		return;
	drawlogo();
}

#ifdef REMOTE
/* the spinner at the left end of the status line: the display draws it
 * and turns it */
static void drawspin()
{
	if (!headless)
		g_spin(spinon, M, viewh + 2 + (fh - SPW) / 2);
}

static void spin()
{
}
#else
static void dot(b, x, y)
unsigned char *b;
int x, y;
{
	b[y * 2 + x / 8] |= 0x80 >> (x & 7);
}

/* the spinner at the left end of the status line: 8 dots in a circle,
 * the one that leads big, the 2 behind it smaller */
static void drawspin()
{
	static unsigned char b[SPW * 2];
	int j, a, x, y;

	if (headless)
		return;
	for (j = 0; j < SPW * 2; ++j)
		b[j] = 0;
	for (j = 0; spinon && j < 8; ++j) {
		a = (spinf - j + 8) & 7;	/* 0 leads */
		x = spx[j];
		y = spy[j];
		dot(b, x, y);
		if (a <= 2) {
			dot(b, x - 1, y);
			dot(b, x + 1, y);
			dot(b, x, y - 1);
			dot(b, x, y + 1);
		}
		if (a == 0) {
			dot(b, x - 1, y - 1);
			dot(b, x + 1, y - 1);
			dot(b, x - 1, y + 1);
			dot(b, x + 1, y + 1);
		}
	}
	g_bits(M, viewh + 2 + (fh - SPW) / 2, SPW, SPW, b, 2);
}

/* the spinner a step on: 8 steps a second by the display's clock, or,
 * if it has none, a step each time the network waits */
static void spin()
{
	long t;
	int f;

	if (!spinon || headless)
		return;
	t = g_ms();
	f = t < 0 ? (spinf + 1) & 7 : (int)((t / 125) & 7);
	if (f == spinf)
		return;
	spinf = f;
	drawspin();
	relogo();
	g_flush();
}
#endif

/* 1 if WRP's picture comes again after rsec seconds with no keys (-r):
 * keys went to the page since its last picture, it is not a password
 * box, and the display has a clock (t: g_ms()) */
static int refreshon(t)
long t;
{
	return direct && rdue && rsec > 0 && t >= 0 && pfoc != F_PASS;
}

/* The wait bar, beside the box's text while that picture is due: a block
 * for each second left (10 at most), in a box. They go out one at a time,
 * and at 0 the picture comes. */
static int waitn()
{
	return rsec < 10 ? rsec : 10;
}

/* the blocks left at t (0: the picture is due) */
static int waitleft(t)
long t;
{
	long all = rsec * 1000L, left = all - (t - klast);

	if (t < klast || left <= 0)	/* t < klast: the clock went round */
		return 0;
	return (int)((left * waitn() + all - 1) / all);
}

/* the bar: all of it, or (all 0) only the blocks */
static void drawwait(all)
int all;
{
	int n = waitn(), y = viewh + 3, h = fh - 2, j;

	if (headless)
		return;
	if (all) {
		g_fill(wx, y, n * 6 + 2, h, 1);
		g_fill(wx + 1, y + 1, n * 6, h - 2, 0);
	}
	for (j = 0; j < n; ++j)	/* as far apart as the letters */
		g_fill(wx + 2 + j * 6, y + 2, 4, h - 4, j < kwait);
}

static void drawstatus()
{
	char *v = vers();
	int n, x = M, w = sright() - M, vw = versw();

	if (headless)
		return;
#ifdef REMOTE
	if (!spinon)		/* the display takes its own dot away */
		g_spin(0, 0, 0);
#endif
	g_fill(0, viewh, winw, winh - viewh, 0);
	g_fill(0, viewh, winw, 1, 1);
	if (spinon) {		/* the text goes right of it */
		drawspin();
		x += SPW + M;
		w -= SPW + M;
	}
	if (plen > 0) {
		drawprog(1);
		w -= pbarw() + M;
	} else if (rbar)	/* REMOTE: the display's own bar is there */
		w -= pbarw() + M;
	if (kwait >= 0)		/* the wait bar goes right of the text */
		w -= waitn() * 6 + 2 + 2 * M;
	n = len(sline);
	while (n > 0 && tw(sline, n) > w)
		--n;
	if (n > 0)
		g_text(x, viewh + 2, sline, n, 0);
	if (kwait >= 0) {
		wx = x + (n > 0 ? tw(sline, n) : 0) + 2 * M;
		drawwait(1);
	}
	if (vw > 0)		/* Archaic's version at the right end */
		g_text(winw - M - vw, viewh + 2, v, len(v), 0);
}

/* the spinner starts (on 1) or stops */
static void spinto(on)
int on;
{
	if (on == spinon)
		return;
	spinon = on;
	if (!headless) {
		drawstatus();
		relogo();
		g_flush();
	}
}

/* the status line to the screen, and with -v to the log */
static void showstatus()
{
	if (headless) {
		if (verbose)
			printf("status: %s\n", sline);
		return;
	}
	if (verbose) {
		fprintf(stderr, "archaic: %s\n", sline);
		fflush(stderr);		/* SunOS 3 buffers it in a file */
	}
	drawstatus();
	g_flush();
}

void say(s)
char *s;
{
	plen = 0;
	kwait = -1;
	pinfo = 0;
	scopy(sline, s, (int)sizeof sline);
	showstatus();
}

static int same(a, b)
char *a, *b;
{
	while (*a && *a == *b) {
		++a;
		++b;
	}
	return *a == *b;
}

/* status s with the progress bar at got of n bytes (n <= 0: no bar).
 * Only what changed is drawn again. */
static void sayp(s, got, n)
char *s;
long got, n;
{
	if (n < 0)
		n = 0;
	if (same(s, sline) && (n > 0) == (plen > 0)) {
		pgot = got;
		plen = n;
		if (n > 0 && !headless && pblack(pbarw() - 4) != pdone) {
			drawprog(0);
			g_flush();
		}
		return;
	}
	pgot = got;
	plen = n;
	kwait = -1;
	scopy(sline, s, (int)sizeof sline);
	showstatus();
}

/* n bytes, for the status line */
static char *bytes(n)
long n;
{
	if (n < 1024)
		sprintf(nb, "%ld bytes", n);
	else
		sprintf(nb, "%ld KB", (n + 512) / 1024);
	return nb;
}

/* The type of the picture that comes, for the status line: GIF, ABM,
 * ABM3, AB8 ... It is the answer's type (image/x-abm3) with no image/
 * and no x-, in capitals. "" if no picture comes. */
static char *ptype()
{
	static char t[12];
	char *p = http_type;
	int i;

	t[0] = 0;
	if (!strnieq(p, "image/", 6))
		return t;
	p += 6;
	if (p[0] == 'x' && p[1] == '-')
		p += 2;
	for (i = 0; p[i] && i < (int)sizeof t - 1; ++i)
		t[i] = p[i] >= 'a' && p[i] <= 'z' ? p[i] + 'A' - 'a' : p[i];
	t[i] = 0;
	return t;
}

/* what is coming, and how much of it has come */
static void progress()
{
	static char lab[80];
	long g = http_got, n = http_len;
	char *t = ptype();
	int k;

	if (!what[0])
		return;
	/* what comes, and for a picture its type: "Picture part 3 of 9
	 * (ABM3)", "Picture part 4 of 9 (ahead, ABM3)" */
	scopy(lab, what, 60);
	k = len(lab);
	if (!strnieq(lab, "Picture", 7))
		;			/* a page: no type */
	else if (t[0] && k > 0 && lab[k - 1] == ')')
		sprintf(lab + k - 1, ", %s)", t);
	else if (t[0])
		sprintf(lab + k, " (%s)", t);
#ifdef REMOTE
	/* a picture goes on to the terminal, which shows its rows as they
	 * come: the line is too slow for a count of its bytes */
	if (!headless && strnieq(lab, "Picture", 7)) {
		sprintf(msg, "%s: %s", lab, bytes(n > 0 ? n : g));
		sayp(msg, 0L, 0L);
		return;
	}
#endif
	if (n > 0 && n < 1024)
		sprintf(msg, "%s: %ld of %ld bytes", lab, g, n);
	else if (n > 0)
		sprintf(msg, "%s: %ld of %ld KB", lab, (g + 512) / 1024,
			(n + 512) / 1024);
	else
		sprintf(msg, "%s: %s", lab, bytes(g));
	sayp(msg, g, n);
}

/* update.c: what is coming, for the status line ("": nothing shows) */
void ui_what(s)
char *s;
{
	scopy(what, s, (int)sizeof what);
}

/* update.c: how much of it has come */
void ui_prog()
{
	progress();
}

/* WRP's url field gets a clear button at its right end, while it has
 * text: a white x in a black circle. A click on it empties the field. */
#define XW 11
static char *xicon[] = {
	"....###....",
	"..#######..",
	".#.#####.#.",
	".##.###.##.",
	"####.#.####",
	"#####.#####",
	"####.#.####",
	".##.###.##.",
	".#.#####.#.",
	"..#######..",
	"....###...."
};

/* picture p, w x h (24 x 24 at most), at x, y; upside down if flip */
static void pict(x, y, p, w, h, flip)
int x, y, w, h, flip;
char **p;
{
	static unsigned char b[24 * 3];
	int bpl = (w + 7) / 8, r, c;
	char *s;

	for (r = 0; r < h * bpl; ++r)
		b[r] = 0;
	for (r = 0; r < h; ++r) {
		s = p[flip ? h - 1 - r : r];
		for (c = 0; c < w && s[c]; ++c)
			if (s[c] == '#')
				b[r * bpl + c / 8] |= 0x80 >> (c & 7);
	}
	g_bits(x, y, w, h, b, bpl);
}

/* Is it WRP's url field? */
static int isurl(it)
Item *it;
{
	return it->type == I_FIELD && it->name && strieq(it->name, "url") &&
		it->form >= 0 && it->form < MAXFORM && wrpf[it->form];
}

static void drawfield(i)
int i;
{
	Item *it = &items[i];
	int x = it->x, y = it->y - top, room = it->w - 2 * PAD - 4, n, k;
	char *s = it->val;

	fill(x + 1, y + 1, it->w - 2, it->h - 2, 0);
	box(x, y, it->w, it->h);
	n = len(s);
	if (isurl(it)) {
		room -= XW + PAD;
		k = y + (it->h - XW) / 2;
		if (n > 0 && k >= 0 && k + XW <= viewh &&
			x + it->w - 1 - PAD <= vieww)
			pict(x + it->w - 1 - PAD - XW, k, xicon, XW, XW, 0);
	}
	if (it->pass) {
		for (k = 0; k < n; ++k)
			stars[k] = '*';
		s = stars;
	}
	for (k = n; k > 0 && tw(s + n - k, k) > room; --k)
		;
#ifdef REMOTE
	/* a slow line: a text that is too long moves 8 letters at a time,
	 * so that most keys change one letter on the screen, not all */
	if (k < n)
		k = n - (n - k + 7) / 8 * 8;
	if (k < 0)
		k = 0;
#endif
	text(x + 1 + PAD, y + 1 + PAD, s + n - k, k);
	if (i == focus)
		fill(x + 1 + PAD + tw(s + n - k, k), y + 1 + PAD, 1, fh, 1);
}

/* WRP's buttons get pictures, like the buttons of a real browser. (WRP
 * names them with 2 letters because old browsers can only show text on
 * a button.) Bk back, St stop, Re reload, Up and Dn scroll the page;
 * Bs and Rt are Backspace and Return for the K field. # is black. */
#define IW 13
#define IH 11
static char *icons[] = {
	"Bk",
	".....#.......",
	"....##.......",
	"...###.......",
	"..####.......",
	".############",
	"#############",
	".############",
	"..####.......",
	"...###.......",
	"....##.......",
	".....#.......",
	"St",
	"....#####....",
	"...#.....#...",
	"..#.#####.#..",
	".#.#######.#.",
	".#.#######.#.",
	".#.#######.#.",
	".#.#######.#.",
	".#.#######.#.",
	"..#.#####.#..",
	"...#.....#...",
	"....#####....",
	"Re",
	"....#####..#.",
	"..#######.##.",
	"..###...####.",
	".##.....####.",
	".##....#####.",
	".##..........",
	".##..........",
	".##.......##.",
	"..###...###..",
	"..#########..",
	"....#####....",
	"Up",
	"......#......",
	".....###.....",
	"....#####....",
	"...#######...",
	"..#########..",
	".###########.",
	".....###.....",
	".....###.....",
	".....###.....",
	".....###.....",
	".....###.....",
	"Dn",
	".....###.....",
	".....###.....",
	".....###.....",
	".....###.....",
	".....###.....",
	".###########.",
	"..#########..",
	"...#######...",
	"....#####....",
	".....###.....",
	"......#......",
	"Bs",
	".....########",
	"....#########",
	"...##########",
	"..####.###.##",
	".######.#.###",
	"########.####",
	".######.#.###",
	"..####.###.##",
	"...##########",
	"....#########",
	".....########",
	"Rt",
	"...........##",
	"...........##",
	"...#.......##",
	"..##.......##",
	".###.......##",
	"#############",
	"#############",
	".###.........",
	"..##.........",
	"...#.........",
	".............",
	0
};

/* the picture of button it, or 0: only WRP's buttons (NAME=Fn) have one */
static char **icon(it)
Item *it;
{
	int i;

	if (it->type != I_BUTTON || it->form < 0 || it->form >= MAXFORM ||
		!wrpf[it->form] || !it->name || !strieq(it->name, "Fn") ||
		!it->text)
		return (char **)0;
	for (i = 0; icons[i]; i += IH + 1)
		if (strieq(icons[i], it->text))
			return &icons[i + 1];
	return (char **)0;
}

/* a picture p at x, y: only when all of it is on the page part. It is IH
 * rows high, and as wide as its rows. */
static void drawicon(x, y, p)
int x, y;
char **p;
{
	int w;

	w = len(p[0]);
	if (y >= 0 && y + IH <= viewh && x + w <= vieww)
		pict(x, y, p, w, IH, 0);
}

/* WRP's one-letter labels get pictures too: Z a magnifying glass for the
 * zoom, C a palette for the colors, D a dither pattern, K a keyboard for
 * the keys to send. On a black and white display, C (WRP's one menu) has
 * only the dither: it gets D's picture. Z and D are narrower than the
 * others: with the 3B1's 9-pixel font, WRP's form then still fits on one
 * line (680 of 682). */
static char *kicon[] = {
	".............",
	".###########.",
	"#############",
	"##.#.#.#.#.##",
	"#############",
	"###.#.#.#.###",
	"#############",
	"##.#.....#.##",
	"#############",
	".###########.",
	"............."
};

static char *cicon[] = {
	"...#######...",
	".###########.",
	"##..##..#####",
	"##..##..#####",
	"#############",
	"#..##########",
	"#..######....",
	"########.....",
	"########.....",
	".#########...",
	"...#######..."
};

static char *zicon[] = {
	"..####.....",
	".##..##....",
	"##....##...",
	"#......#...",
	"#......#...",
	"##....##...",
	".##..###...",
	"..#######..",
	".......###.",
	"........###",
	".........##"
};

static char *dicon[] = {
	".........",
	"#.#.#.#.#",
	".#.#.#.#.",
	"#.#.#.#.#",
	".#.#.#.#.",
	"#.#.#.#.#",
	".#.#.#.#.",
	"#.#.#.#.#",
	".#.#.#.#.",
	"#.#.#.#.#",
	"........."
};

/* the picture of word it, or 0: only the label of WRP's K field and of
 * its C, Z and D menus has one. A label is the word just before them,
 * their NAME. */
static char **lpict(it)
Item *it;
{
	Item *f = it + 1;

	if (it->type != I_TEXT || it->href || it->form < 0 ||
		it->form >= MAXFORM || !wrpf[it->form] ||
		it - items + 1 >= nitems || f->form != it->form || !f->name ||
		!strieq(it->text, f->name))
		return (char **)0;
	if (f->type == I_FIELD && strieq(f->name, "k"))
		return kicon;
	if (f->type != I_SELECT)
		return (char **)0;
	if (strieq(f->name, "c"))	/* black and white: WRP's one menu */
		return cmenu ? cicon : dicon;
	if (strieq(f->name, "z"))
		return zicon;
	if (strieq(f->name, "d"))
		return dicon;
	return (char **)0;
}

static void drawbutton(i)
int i;
{
	Item *it = &items[i];
	int x = it->x, y = it->y - top, w = it->w, h = it->h, n;
	char **p = icon(it);

	fill(x, y, w, h, 0);
	box(x, y, w - 1, h - 1);
	fill(x + 1, y + h - 1, w - 1, 1, 1);	/* shadow */
	fill(x + w - 1, y + 1, 1, h - 1, 1);
	if (p)
		drawicon(x + (w - 1 - IW) / 2, y + 1 + (h - 3 - IH) / 2, p);
	else {
		n = len(it->text);
		text(x + (w - 1 - tw(it->text, n)) / 2, y + 1 + PAD, it->text,
			n);
	}
	if (i == pressed)
		inv(x + 1, y + 1, w - 3, h - 3);
}

static void drawselect(i)
int i;
{
	Item *it = &items[i];
	int x = it->x, y = it->y - top, w = it->w, h = it->h, a = h - 2, n, j;
	char *s = it->sel >= 0 ? opts[it->opt + it->sel].text : empty;

	fill(x + 1, y + 1, w - 2, h - 2, 0);
	box(x, y, w, h);
	n = len(s);
	while (n > 0 && tw(s, n) > w - a - 2 * PAD - 3)
		--n;
	text(x + 1 + PAD, y + 1 + PAD, s, n);
	fill(x + w - 1 - a, y + 1, 1, h - 2, 1);	/* the arrow */
	for (j = 0; j < 4; ++j)
		fill(x + w - 1 - a / 2 - 3 + j, y + h / 2 - 2 + j, 7 - 2 * j, 1, 1);
}

/* rows r up to r + h of picture im, at x, y */
static void drawpic(x, y, w, h, im, r)
int x, y, w, h;
Image *im;
long r;
{
	unsigned char *p = im->bits + r * im->bpl;

	if (im->depth != 8)
		g_bits(x, y, w, h, p, im->bpl);
	else if (im->pal)
		g_pix(x, y, w, h, p, im->bpl, im->pal);
}

/* screen rows r0 up to r1 of the tall picture's frame: the slices that
 * are here, white where none is (rows still on their way). Each pixel
 * is drawn once, so a scroll shows no white first (redraw, blank). */
static void drawtall(r0, r1)
int r0, r1;
{
	Item *it = &items[tall];
	Slice *s = slices;
	int y = it->y - top, a, b, i, sb, w, fw;
	long p = 0, q;

	a = y > r0 ? y : r0;
	if (a < 0)
		a = 0;
	b = y + it->h;
	if (b > r1)
		b = r1;
	if (b > viewh)
		b = viewh;
	fw = it->x + it->w > vieww ? vieww - it->x : it->w;
	if (fw <= 0)
		return;
#ifdef REMOTE
	if (!headless) {	/* the display has the slices: it draws them */
		if (a < b)
			g_view(it->x, y, fw, it->h, oy, a, b);
		return;
	}
#endif
	while (a < b) {
		/* the slice at row a; or else, where the next one starts */
		q = b;
		for (i = 0; i < NSLICE; ++i) {
			s = &slices[i];
			if (!s->state || !s->im.bits)
				continue;
			p = y + s->y0 - oy;	/* the screen row of its first row */
			if (p <= a && p + s->im.h > a)
				break;
			if (p > a && p < q)
				q = p;
		}
		if (i == NSLICE) {
			fill(it->x, a, fw, (int)q - a, 0);
			a = (int)q;
			continue;
		}
		sb = p + s->im.h < b ? (int)(p + s->im.h) : b;
		w = it->x + s->im.w > vieww ? vieww - it->x : s->im.w;
		if (w > 0)
			drawpic(it->x, a, w, sb - a, &s->im, a - p);
		if (w < fw)
			fill(it->x + w, a, fw - w, sb - a, 0);
		a = sb;
	}
}

/* screen rows r0 up to r1 of image item i */
static void drawimage(i, r0, r1)
int i, r0, r1;
{
	Item *it = &items[i];
	Image *im = it->img >= 0 ? &imgs[it->img] : 0;
	int y = it->y - top, a, b, w;

	if (i == tall) {
		drawtall(r0, r1);
		return;
	}
	if (!im || !im->bits) {
		box(it->x, y, it->w, it->h);
		return;
	}
	a = y > r0 ? y : r0;
	if (a < 0)
		a = 0;
	b = y + im->h;
	if (b > r1)
		b = r1;
	if (b > viewh)
		b = viewh;
	w = it->x + im->w > vieww ? vieww - it->x : im->w;
	if (b > a && w > 0)
		drawpic(it->x, a, w, b - a, im, (long)(a - y));
}

static void drawpop()
{
	Item *it = &items[popup];
	Opt *o;
	int j, n, ty;

#ifdef REMOTE
	g_hole(px, py, pw, ph);	/* no rows of a slice that comes show here */
#endif
	fill(px, py, pw, ph, 0);
	box(px, py, pw, ph);
	for (j = 0; j < it->nopt && 1 + (j + 1) * prow < ph; ++j) {
		o = &opts[it->opt + j];
		ty = py + 1 + j * prow;
		n = len(o->text);
		while (n > 0 && tw(o->text, n) > pw - 2 * PAD - 2)
			--n;
		text(px + 1 + PAD, ty + 1, o->text, n);
		if (o->dis)		/* can't be chosen: a dotted line */
			for (n = 0; n < pw - 2 * PAD - 2; n += 2)
				fill(px + 1 + PAD + n, ty + prow / 2, 1, 1, 1);
		if (j == it->sel)
			inv(px + 1, ty, pw - 2, prow);
	}
}

/* how far the page scrolls: to its end. With a tall picture, only to the
 * end of the frame, if the window is too small for all of it: the form
 * stays at the top, and WRP's last line below the window. */
static int maxtop()
{
	int m;

	if (tall >= 0)
		m = items[tall].y + items[tall].h + M - viewh;
	else
		m = doch - viewh;
	return m > 0 ? m : 0;
}

/* The page's place, for the scroll bar: top and the frame's oy as one
 * number, 0 up to maxpos(). Down, the picture moves first in its frame,
 * then the page (if the frame does not fit); up, first the page. */
static long curpos()
{
	return top + (tall >= 0 ? oy : 0L);
}

static long maxpos()
{
	return maxtop() + (tall >= 0 ? (long)(items[tall].ih - items[tall].h) : 0L);
}

/* how much of it shows: the frame, or the page part */
static long vispos()
{
	return tall >= 0 ? (long)items[tall].h : (long)viewh;
}

/* Archaic's scroll bar: the shaft is rows *a up to *b (with the lines
 * of the arrow boxes), the elevator rows *ey up to *ey + *eh. 0 if the
 * page part is too low for an elevator. */
static int barpos(a, b, ey, eh)
int *a, *b, *ey, *eh;
{
	long m = maxpos(), v = vispos(), t;

	*a = SBH;
	*b = viewh - SBH;
	t = *b - *a;
	*ey = *a;
	*eh = (int)t;
	if (t < SBH + 2)
		return 0;
	if (m > 0) {
		*eh = (int)(t * v / (v + m));
		if (*eh < SBH)
			*eh = SBH;
		*ey = *a + (int)((t - *eh) * curpos() / m);
	}
	return 1;
}

/* the dots of the shaft: 1 in 8, as GEM's */
static unsigned char pat[68 * 2];

/* the shaft at x, w wide, rows y0 up to y1 */
static void shaft(x, w, y0, y1)
int x, w, y0, y1;
{
	int y, n;

	for (y = y0; y < y1; y += n) {
		n = y1 - y < 64 ? y1 - y : 64;
		g_bits(x, y, w, n, pat + 2 * (y & 3), 2);
	}
}

/* an arrow box of the bar at x, y (w is 16): the arrow up, or down if
 * flip; black while it is held down. One g_bits, so it does not
 * flicker when it repeats. */
static void arrowbox(x, y, w, flip, held)
int x, y, w, flip, held;
{
	static unsigned char b[SBH * 2];
	int r, c, k, ax = (w - AW) / 2, ay = flip ? (SBH - AH + 1) / 2 :
		(SBH - AH) / 2;
	char *s;

	for (r = 0; r < SBH; ++r) {
		b[2 * r] = b[2 * r + 1] = held ? 0377 : 0;
		if (r < ay || r >= ay + AH)
			continue;
		s = arrow[flip ? AH - 1 - (r - ay) : r - ay];
		for (c = 0; c < AW && s[c]; ++c)
			if (s[c] == '#') {
				k = ax + c;
				b[2 * r + k / 8] ^= 0200 >> (k & 7);
			}
	}
	g_bits(x, y, w, SBH, b, 2);
}

/* Archaic's scroll bar. Each pixel is drawn once: no white first. */
static void drawbar()
{
	static int made;
	int x = vieww + 1, w = SBW - 1, a, b, ey, eh, y;

	if (!made) {
		for (y = 0; y < 68; ++y)
			pat[2 * y] = pat[2 * y + 1] = (y & 1) ? ((y & 2) ? 0x11 : 0x44) : 0;
		made = 1;
	}
	g_fill(vieww, 0, 1, viewh, 1);		/* the line left of it */
	if (viewh < 2 * SBH + 2) {
		g_fill(x, 0, w, viewh, 0);
		return;
	}
	arrowbox(x, 0, w, 0, bpart == B_UP);
	g_fill(x, SBH, w, 1, 1);
	arrowbox(x, viewh - SBH, w, 1, bpart == B_DN);
	g_fill(x, viewh - SBH - 1, w, 1, 1);
	if (!barpos(&a, &b, &ey, &eh)) {
		g_fill(x, SBH + 1, w, viewh - 2 * SBH - 2, 0);
		return;
	}
	shaft(x, w, a + 1, ey);			/* above the elevator, */
	shaft(x, w, ey + eh, b - 1);		/* and below it */
	g_fill(x, ey + 1, w, eh - 2, 0);	/* the elevator */
	g_fill(x, ey, w, 1, 1);
	g_fill(x, ey + eh - 1, w, 1, 1);
}

/* the scroll bar shows the page's place: Archaic's own, or the system's */
static void showbar()
{
	long p, m, v;

	if (headless)
		return;
	if (bar) {
		drawbar();
		return;
	}
	p = curpos();
	m = maxpos();
	v = vispos();
	if (p != lpos || m != lmax || v != lvis) {
		lpos = p;
		lmax = m;
		lvis = v;
		g_sbar(p, m, v);
	}
}

/* white for x0 up to x1, y0 up to y1 of the page part, but not under the
 * tall picture's frame: drawtall() draws all of that */
static void blank(x0, y0, x1, y1)
int x0, y0, x1, y1;
{
	Item *it;
	int fx0, fx1, fy0, fy1, a, b;

	if (tall < 0) {
		fill(x0, y0, x1 - x0, y1 - y0, 0);
		return;
	}
	it = &items[tall];
	fx0 = it->x;
	fx1 = it->x + it->w;
	fy0 = it->y - top;
	fy1 = fy0 + it->h;
	if (fx0 >= x1 || fx1 <= x0 || fy0 >= y1 || fy1 <= y0) {
		fill(x0, y0, x1 - x0, y1 - y0, 0);
		return;
	}
	if (y0 < fy0)		/* above the frame, */
		fill(x0, y0, x1 - x0, fy0 - y0, 0);
	if (y1 > fy1)		/* below it, */
		fill(x0, fy1, x1 - x0, y1 - fy1, 0);
	a = y0 > fy0 ? y0 : fy0;
	b = y1 < fy1 ? y1 : fy1;
	if (x0 < fx0)		/* left of it, */
		fill(x0, a, fx0 - x0, b - a, 0);
	if (x1 > fx1)		/* right of it */
		fill(fx1, a, x1 - fx1, b - a, 0);
}

/* the box in the middle of an empty window (nbox): its title in white
 * on black, then its lines */
static void drawnbox()
{
	static char a[100], b[120];
	char *ln[7];
	int n, i, k, w, h, x, y, lh = fh + 2, tb = fh + 6;

	if (headless || nitems > 0 || !nbox)
		return;
	sprintf(a, "Address: %.60s", nbat);
	ln[1] = a;
	if (nbox == NB_FAIL) {
		sprintf(b, "Error: %.100s", nbwhy);
		ln[0] = "Unable to connect to WRP";
		ln[2] = b;
		ln[3] = "";
		ln[4] = "Ensure WRP is up and running.";
		ln[5] = "To use another address: archaic HOST:PORT";
		ln[6] = "Return: try again";
		n = 7;
	} else {
		ln[0] = nbox == NB_CONNECT ? "Connecting to WRP" :
			"Waiting for WRP";
		ln[2] = "Esc: stop";
		n = 3;
	}
	w = 0;
	for (i = 0; i < n; ++i)
		if ((k = tw(ln[i], len(ln[i]))) > w)
			w = k;
	w += 4 * cw + 4;		/* 2 letters each side, the border */
	h = tb + (n - 1) * lh + 2 * (lh / 2) + 2;
	x = (vieww - w) / 2;
	y = (viewh - h) / 2;
	if (x < 0)
		x = 0;
	if (y < 0)
		y = 0;
	fill(x, y, w, tb, 1);			/* the title bar, */
	fill(x, y + tb, 2, h - tb, 1);		/* the border, */
	fill(x + w - 2, y + tb, 2, h - tb, 1);
	fill(x + 2, y + h - 2, w - 4, 2, 1);
	fill(x + 2, y + tb, w - 4, h - tb - 2, 0);	/* the inside */
	k = len(ln[0]);
	i = x + (w - tw(ln[0], k)) / 2;
	while (k > 0 && i + tw(ln[0], k) > vieww)
		--k;
	if (k > 0 && y + 3 + fh <= viewh)
		g_text(i, y + 3, ln[0], k, 1);
	for (i = 1; i < n; ++i)
		text(x + 2 + 2 * cw, y + tb + lh / 2 + (i - 1) * lh + 1, ln[i],
			len(ln[i]));
}

/* draw the part x, y, w, h of the window again */
static void redraw(rx, ry, rw, rh)
int rx, ry, rw, rh;
{
	Item *it;
	int i, y, r1 = ry + rh, r = rx + rw;
	char **p;

	if (headless)
		return;
#ifdef REMOTE
	if (popup < 0)		/* the list is gone: see drawpop */
		g_hole(0, 0, 0, 0);
#endif
	if (r > vieww)
		r = vieww;
	if (ry < viewh && rx < r) {
		blank(rx, ry, r, r1);
		for (i = 0; i < nitems; ++i) {
			it = &items[i];
			y = it->y - top;
			if (it->w <= 0 || it->h <= 0 || y >= r1 || y + it->h <= ry ||
				it->x >= r || it->x + it->w <= rx)
				continue;
			switch (it->type) {
			case I_TEXT:
				if ((p = lpict(it)) != 0) {
					drawicon(it->x, y, p);
					break;
				}
				text(it->x, y, it->text, len(it->text));
				if (it->href)
					fill(it->x, y + fb + 1, it->w, 1, 1);
				break;
			case I_FIELD:
				drawfield(i);
				break;
			case I_BUTTON:
				drawbutton(i);
				break;
			case I_SELECT:
				drawselect(i);
				break;
			case I_IMAGE:
				drawimage(i, ry, r1);
				break;
			}
		}
		if (lgx >= 0 && lgx < r && lgx + LGW > rx && lgy - top < r1 &&
			lgy - top + LGH > ry)
			drawlogo();
		drawnbox();
		if (popup >= 0 && ry < py + ph && r1 > py && rx < px + pw &&
			r > px)
			drawpop();
	}
	if (ry < viewh && (!bar || rx + rw > vieww))
		showbar();
	if (r1 > viewh)
		drawstatus();
	g_flush();
}

static void drawone(i)
int i;
{
	if (i >= 0 && i < nitems)
		redraw(items[i].x, items[i].y - top, items[i].w, items[i].h);
}

/* http.c: what http_open() does now (H_CONNECT, H_WAIT, H_BODY; 0 at
 * the end). ui_poll() counts the seconds of the wait. With no page,
 * the box in the middle says it too. */
void ui_note(p)
int p;
{
	int k;

	phase = p;
	tphase = now();
	tshown = 0;
	if (p == H_CONNECT)
		sprintf(nbat, "%.60s:%d", http_host, http_port);
	if (nitems == 0 && (p == H_CONNECT || p == H_WAIT)) {
		k = p == H_CONNECT ? NB_CONNECT : NB_WAIT;
		if (nbox != k) {
			nbox = k;
			redraw(0, 0, winw, viewh);
		}
	}
	if (!p || !what[0])
		return;
	if (p == H_CONNECT)
		sprintf(msg, "%.50s: connecting to %.60s port %d", what,
			http_host, http_port);
	else if (p == H_WAIT)
		sprintf(msg, "%.50s: waiting for %.60s", what, http_host);
	else {
		progress();
		return;
	}
	say(msg);
}

static void openpop(i)
int i;
{
	Item *it = &items[i];
	int j, k, w;

	prow = fh + 2;
	w = it->w;
	for (j = 0; j < it->nopt; ++j) {
		k = tw(opts[it->opt + j].text, len(opts[it->opt + j].text)) + 2 * PAD + 2;
		if (k > w)
			w = k;
	}
	if (w > vieww)
		w = vieww;
	k = it->nopt;
	if (k * prow + 2 > viewh)
		k = (viewh - 2) / prow;
	pw = w;
	ph = k * prow + 2;
	px = it->x;
	if (px + pw > vieww)
		px = vieww - pw;
	if (px < 0)
		px = 0;
	py = it->y - top + it->h;
	if (py + ph > viewh)
		py = it->y - top - ph;
	if (py < 0)
		py = viewh - ph;
	if (py < 0)
		py = 0;
	popup = i;
	if (!headless) {
		drawpop();
		g_flush();
	}
}

static void closepop()
{
	if (popup < 0)
		return;
	popup = -1;
	redraw(px, py, pw, ph);
}

static void size(it)
Item *it;
{
	Image *im;
	int j, k, w;
	char **p;

	it->w = it->h = 0;
	switch (it->type) {
	case I_TEXT:
		if ((p = lpict(it)) != 0) {
			it->w = len(p[0]);
			it->h = IH;
			break;
		}
		it->w = tw(it->text, len(it->text));
		it->h = fh;
		break;
	case I_FIELD:
		it->w = it->size * cw + 2 * PAD + 4;
		if (isurl(it))		/* and its clear button */
			it->w += XW + PAD;
		it->h = fh + 2 * PAD + 2;
		break;
	case I_BUTTON:
		it->w = (icon(it) ? IW : tw(it->text, len(it->text))) +
			2 * BPAD + 3;
		it->h = fh + 2 * PAD + 2;
		break;
	case I_SELECT:
		w = 2 * cw;
		for (j = 0; j < it->nopt; ++j) {
			k = tw(opts[it->opt + j].text, len(opts[it->opt + j].text));
			if (k > w)
				w = k;
		}
		it->h = fh + 2 * PAD + 2;
		it->w = w + 2 * PAD + 3 + it->h - 2;
		break;
	case I_IMAGE:
		im = it->img >= 0 ? &imgs[it->img] : 0;
		if (tall >= 0 && it == &items[tall]) {	/* the tall picture's frame */
			it->w = it->iw;
			it->h = tallh;
		} else if (im && im->w > 0) {
			it->w = im->w;
			it->h = im->h;
		} else {
			it->w = it->iw > 0 ? it->iw : 24;
			it->h = it->ih > 0 ? it->ih : 24;
		}
		break;
	}
}

/* The line of items l0 up to i, at y, ends at x. If WRP's url field is
 * in it, the field gets the room left in the line: the items right of it
 * go to the right end. Right of them goes Archaic's logo, if it fits.
 * Returns the line's height (the logo's, if that is more). */
static int stretch(l0, i, x, y, lh)
int l0, i, x, y, lh;
{
	int j, u, d = vieww - M - x;

	for (u = l0; u < i && !(isurl(&items[u]) && items[u].w > 0); ++u)
		;
	if (u >= i || d < 0)
		return lh;
	if (d >= LGW + 2 * M) {		/* the logo fits */
		if (LGH > lh)
			lh = LGH;
		lgx = vieww - M - LGW;
		lgy = y + (lh - LGH) / 2;
		d -= LGW + 2 * M;
	}
	items[u].w += d;
	for (j = u + 1; j < i; ++j)
		items[j].x += d;
	return lh;
}

/* place the items in lines, left to right, as wide as the window */
static void place()
{
	Item *it;
	int i, j, x, y, lh, l0, sp, gap;

	lgx = -1;
	x = y = M;
	lh = l0 = 0;
	gap = 1;		/* no gap needed: nothing since the last one */
	for (i = 0; i <= nitems; ++i) {
		it = i < nitems ? &items[i] : 0;
		if (it)
			size(it);
		if (!it || it->type == I_BR || it->type == I_PARA) {
			if (lh > 0) {
				lh = stretch(l0, i, x, y, lh);
				for (j = l0; j < i; ++j)
					items[j].y = y + (lh - items[j].h) / 2;
				y += lh + 2;
				gap = 0;
			} else if (it && it->type == I_BR && y > M)
				y += fh / 2;
			if (it && it->type == I_PARA && !gap && y > M) {
				y += fh / 2;
				gap = 1;
			}
			if (it)
				it->x = x, it->y = y;
			x = M;
			lh = 0;
			l0 = i + 1;
			continue;
		}
		if (it->w <= 0) {
			it->x = x;
			continue;
		}
		sp = it->sp && x > M ? cw : 0;
		if (x + sp + it->w > vieww - M && x > M) {
			lh = stretch(l0, i, x, y, lh);
			for (j = l0; j < i; ++j)
				items[j].y = y + (lh - items[j].h) / 2;
			y += lh + 2;
			gap = 0;
			x = M;
			sp = lh = 0;
			l0 = i;
		}
		it->x = x + sp;
		x = it->x + it->w;
		if (it->h > lh)
			lh = it->h;
	}
	doch = y + M;
}

/* place the items; the tall picture's frame goes down to the bottom of
 * the window, but not past the end of the picture */
static void layout()
{
	Item *it;
	int h;

	tallh = viewh;
	place();
	if (tall < 0)
		return;
	it = &items[tall];
	h = viewh - it->y - M;
	if (h < 50)
		h = 50;
	if (h > it->ih)
		h = it->ih;
	tallh = h;
	place();
}

/* Is it WRP's one menu for the colors and the dither? Its lines are a
 * number and a letter, as 256d, 128n and 2p. An older WRP's C has only
 * numbers, and its D menu has the dither of 2 colors. */
static int onemenu(it)
Item *it;
{
	char *v;
	int j, n;

	if (it->type != I_SELECT || !it->name || !strieq(it->name, "c"))
		return 0;
	for (j = 0; j < it->nopt; ++j) {
		v = opts[it->opt + j].val;
		n = v ? len(v) : 0;
		if (n > 1 && v[0] >= '0' && v[0] <= '9' &&
			v[n - 1] >= 'a' && v[n - 1] <= 'z')
			return 1;
	}
	return 0;
}

/* Is it one of WRP's settings that Archaic sets itself? w and h always;
 * m, t and c unless -a, and c not if its menu is shown: on a display with
 * colors, and WRP's one menu on a black and white one (not with -c n:
 * then Archaic asks for n colors). */
static int ours(it)
Item *it;
{
	static char *set[] = { "w", "h", "m", "t", "c" };
	int i;

	if (it->form < 0 || it->form >= MAXFORM || !wrpf[it->form] || !it->name)
		return 0;
	for (i = 0; i < (allset ? 2 : 5); ++i)
		if (strieq(it->name, set[i]))
			return i < 4 || !(cmenu || (ncol == 2 && onemenu(it)));
	return 0;
}

/* Is it WRP's C menu, shown? */
static int iscmenu(it)
Item *it;
{
	return it->type == I_SELECT && it->name && strieq(it->name, "c") &&
		it->form >= 0 && it->form < MAXFORM && wrpf[it->form];
}

/* Is it WRP's D menu: what WRP dithers in a black and white picture?
 * (An older WRP: a newer one has it in C.) */
static int isdmenu(it)
Item *it;
{
	return it->type == I_SELECT && it->name && strieq(it->name, "d") &&
		it->form >= 0 && it->form < MAXFORM && wrpf[it->form];
}

/* WRP's C menu: the line chosen last (cval), else (wrpcol) WRP's line,
 * else the first line of the number nearest ncol, and not above it if it
 * can. In WRP's one menu, the first line of a number is WRP's default for
 * it, as 256d and 216n. */
static void setcol(it)
Item *it;
{
	Opt *o;
	int j, v, best = -1, bv = 0;

	for (j = 0; cval[0] && j < it->nopt; ++j) {
		o = &opts[it->opt + j];
		if (!o->dis && o->val && strieq(o->val, cval)) {
			it->sel = j;
			return;
		}
	}
	if (wrpcol && it->sel >= 0 && it->sel < it->nopt) {
		/* WRP's SELECTED line: its -g, 216n by default */
		v = atoin(opts[it->opt + it->sel].val);
		if (v >= 2 && v <= 256)
			ncol = v;
		return;
	}
	for (j = 0; j < it->nopt; ++j) {
		o = &opts[it->opt + j];
		v = atoin(o->val);
		if (o->dis || v < 2)
			continue;
		if (best < 0 || (v <= ncol ? bv > ncol || v > bv :
			bv > ncol && v < bv)) {
			best = j;
			bv = v;
		}
	}
	if (best >= 0)
		it->sel = best;
}

/* A black and white display: WRP's one menu keeps only its lines of 2
 * colors (2p, 2d, 2n). They say what WRP dithers. */
static void only2(it)
Item *it;
{
	Opt *o = &opts[it->opt];
	int j, n = 0;

	for (j = 0; j < it->nopt; ++j)
		if (o[j].dis || atoin(o[j].val) == 2) {
			o[n].val = o[j].val;
			o[n].text = o[j].text;
			o[n].dis = o[j].dis;
			++n;
		}
	it->nopt = n;
}

/* Is it in WRP's form, with a name? */
static int wrpitem(it)
Item *it;
{
	return it->form >= 0 && it->form < MAXFORM && wrpf[it->form] &&
		it->name != 0;
}

/* WRP's word for what has the keyboard on the page (kb, /keys) */
static int fkind(s)
char *s;
{
	if (s && strieq(s, "text"))
		return F_TEXT;
	if (s && strieq(s, "password"))
		return F_PASS;
	return F_NONE;
}

/* A new page: find WRP's form (it has a url and a w field), and hide
 * the settings Archaic sets, each with its one-letter label. With a WRP
 * that takes keys as they are typed (kb), also K, Bs and Rt. */
static void wrpforms()
{
	Item *it;
	int f, i, n;

	for (f = 0; f < nforms && f < MAXFORM; ++f) {
		for (n = i = 0; i < nitems; ++i) {
			it = &items[i];
			if (it->form == f && it->name &&
				(strieq(it->name, "url") || strieq(it->name, "w")))
				++n;
		}
		wrpf[f] = n >= 2;
	}
	for (i = 0; i < nitems; ++i) {
		it = &items[i];
		if (!ours(it))
			continue;
		it->type = I_HIDDEN;
		if (i > 0 && it[-1].type == I_TEXT && it[-1].form == it->form &&
			strieq(it[-1].text, it->name))
			it[-1].type = I_HIDDEN;	/* no name: not sent */
	}
	for (i = 0; !allset && i < nitems; ++i)
		if (iscmenu(&items[i])) {
			if (!cmenu)
				only2(&items[i]);
			setcol(&items[i]);
		}
	/* kb: keys go to the page as they are typed. K, Bs and Rt go. */
	direct = 0;
	pfoc = F_NONE;
	kecho[0] = 0;
	for (i = 0; i < nitems; ++i) {
		it = &items[i];
		if (it->type == I_HIDDEN && wrpitem(it) && strieq(it->name, "kb")) {
			direct = 1;
			pfoc = fkind(it->val);
		}
	}
	for (i = 0; direct && i < nitems; ++i) {
		it = &items[i];
		if (!wrpitem(it))
			continue;
		if (it->type == I_FIELD && strieq(it->name, "k")) {
			it->type = I_HIDDEN;	/* still sent: the keys with Return */
			if (i > 0 && it[-1].type == I_TEXT &&
				it[-1].form == it->form && strieq(it[-1].text, "k"))
				it[-1].type = I_HIDDEN;
		} else if (it->type == I_BUTTON && strieq(it->name, "Fn") &&
			it->text && (strieq(it->text, "Bs") || strieq(it->text, "Rt"))) {
			it->type = I_HIDDEN;
			it->name = 0;		/* not sent */
		}
	}
}

/* The size of WRP's next picture: as wide as the window, and as high as
 * the part of it under the form. The picture comes after the form, where
 * the first thing after the form is now. */
static void picsize(w, h)
int *w, *h;
{
	int i, last = -1, y = doch;

	for (i = 0; i < nitems; ++i)
		if (items[i].form >= 0)
			last = i;
	for (i = last + 1; i < nitems; ++i)
		if (items[i].w > 0 && items[i].h > 0) {
			y = items[i].y;
			break;
		}
	*w = vieww - 2 * M;
#ifdef REMOTE
	*w &= ~31;		/* whole 32-bit words: the terminal's bitmap */
#endif
	*h = viewh - y - M;
	if (*h < 50)
		*h = 50;
}

/* the item at page position x, y, or -1 */
static int hit(x, y)
int x, y;
{
	Item *it;
	int i;

	for (i = 0; i < nitems; ++i) {
		it = &items[i];
		if (it->w > 0 && it->h > 0 && it->type != I_BR &&
			it->type != I_PARA && x >= it->x && x < it->x + it->w &&
			y >= it->y && y < it->y + it->h)
			return i;
	}
	return -1;
}

static void setfocus(i)
int i;
{
	int old = focus;

	focus = i;
	drawone(old);
	drawone(i);
}

static void nextfield()
{
	int i, j;

	for (j = 1; j <= nitems; ++j) {
		i = (focus + j) % nitems;
		if (i >= 0 && items[i].type == I_FIELD) {
			setfocus(i);
			return;
		}
	}
}

/* load url next (post: form data to send, or 0) */
static void go(url, post)
char *url, *post;
{
	url_join(base, url, pendurl);
	pclick = pwide = prefr = 0;
	pendpost = post != 0;
	if (post)
		scopy(pendbody, post, MAXURL);
	pending = 1;
	stop = 1;
}

static void addq(name, val)
char *name, *val;
{
	int n = len(q);

	if (n > 0 && n < MAXURL - 1) {
		q[n++] = '&';
		q[n] = 0;
	}
	url_enc(q, name);
	n = len(q);
	if (n < MAXURL - 1) {
		q[n++] = '=';
		q[n] = 0;
	}
	url_enc(q, val ? val : empty);
}

/* the key that WRP's button b sends to the page (Bs, Rt), else 0 */
static int fnkey(f, b)
int f, b;
{
	Item *it;

	if (b < 0 || f < 0 || f >= MAXFORM || !wrpf[f])
		return 0;
	it = &items[b];
	if (it->type != I_BUTTON || !it->name || !strieq(it->name, "Fn") ||
		!it->text)
		return 0;
	return strieq(it->text, "Bs") ? '\b' : strieq(it->text, "Rt") ? '\r' : 0;
}

/* WRP's K field in form f, if it has text */
static int iskeys(it, f)
Item *it;
int f;
{
	return it->type == I_FIELD && it->form == f && it->name &&
		strieq(it->name, "k") && it->val && it->val[0];
}

/* send form f, with button b (-1: Return in a field) */
static void submit(f, b)
int f, b;
{
	static char kv[MAXVAL + 2];
	Item *it;
	int i, n, w, h, kb;

	if (f < 0 || f >= nforms)
		return;
	/* WRP's Bs or Rt with text in K: WRP would send only the button's
	 * key, so send the text and then that key, as keys */
	kb = fnkey(f, b);
	for (i = 0; kb && i < nitems && !iskeys(&items[i], f); ++i)
		;
	if (i == nitems)
		kb = 0;
	q[0] = 0;
	for (i = 0; i < nitems; ++i) {
		it = &items[i];
		if (it->form != f || !it->name || !it->name[0] || ours(it))
			continue;
		if (kb && iskeys(it, f)) {
			scopy(kv, it->val, MAXVAL);
			n = len(kv);
			kv[n] = kb;
			kv[n + 1] = 0;
			addq(it->name, kv);
		} else if (it->type == I_FIELD || it->type == I_HIDDEN)
			addq(it->name, it->val);
		else if (it->type == I_SELECT && it->sel >= 0)
			addq(it->name, opts[it->opt + it->sel].val);
		else if (it->type == I_BUTTON && i == b && !kb)
			addq(it->name, it->text);
	}
	if (f < MAXFORM && wrpf[f]) {
		picsize(&w, &h);
		sprintf(num, "%d", w);
		addq("w", num);
		sprintf(num, "%d", h);
		addq("h", num);
		addq("sl", "1");	/* the whole page, in slices */
		if (!allset) {
			addq("m", "ismap");
			addq("t", "gif");
			for (i = 0; i < nitems; ++i)
				if (items[i].form == f && iscmenu(&items[i]))
					break;
			if (i == nitems && !wrpcol) {	/* no C menu: Archaic's colors */
				sprintf(num, "%d", ncol);
				addq("c", num);
			}
		}
	}
	if (b >= 0) {
		pressed = b;
		drawone(b);
	}
	url_join(base, forms[f].action, u);
	if (forms[f].post)
		go(u, q);
	else {
		for (n = 0; u[n] && u[n] != '?'; ++n)
			;
		u[n] = 0;
		if (n < MAXURL - 2) {
			u[n] = '?';
			scopy(u + n + 1, q, MAXURL - n - 1);
		}
		go(u, (char *)0);
	}
}

/* scroll to place v of the page (see curpos) */
/* rows y0 up to y1 of the page part, x up to x + w: the pixels move d
 * rows up (down if d < 0), and only the rows that come in are drawn. So
 * a scroll does not flicker, and needs less. 0 if the display did not
 * move them (g_copy): then all of it is drawn again. */
static int shift(x, w, y0, y1, d)
int x, w, y0, y1, d;
{
	int n = d < 0 ? -d : d;

	if (headless)
		return 1;
	if (n == 0 || n >= y1 - y0 || w <= 0)
		return 0;
	if (d > 0) {
		if (!g_copy(x, y0 + n, w, y1 - y0 - n, -n))
			return 0;
		redraw(x, y1 - n, w, n);
	} else {
		if (!g_copy(x, y0, w, y1 - y0 - n, n))
			return 0;
		redraw(x, y0, w, n);
	}
	showbar();
	g_flush();
	return 1;
}

static int sneed();

static void scrollto(v)
long v;
{
	Item *it;
	long r, ooy = oy, m = maxpos();
	int otop = top, opop = popup, a, b, w;

	if (v > m)
		v = m;
	if (v < 0)
		v = 0;
	if (v != curpos()) {
		sdir = v > curpos() ? 1 : -1;
		sstop = 0;
	}
	if (tall >= 0) {
		r = items[tall].ih - items[tall].h;
		oy = v < r ? v : r;
		v -= oy;
	}
	top = (int)v;
	if (top == otop && oy == ooy)
		return;
	if (intest && sneed())		/* the frame waits for a slice: */
		stop = tstop = 1;	/*  the picture test comes later */
	popup = -1;
	if (top == otop && opop < 0) {	/* only the frame changed */
		it = &items[tall];
		a = it->y - top;
		b = a + it->h;
		if (a < 0)
			a = 0;
		if (b > viewh)
			b = viewh;
		w = it->x + it->w > vieww ? vieww - it->x : it->w;
		if (!shift(it->x, w, a, b, (int)(oy - ooy)))
			redraw(0, a, winw, b - a);
	} else if (oy == ooy && opop < 0) {	/* only the page moved */
		if (!shift(0, vieww, 0, viewh, top - otop))
			redraw(0, 0, winw, viewh);
	} else
		redraw(0, 0, winw, viewh);
}

/* scroll d pixels, down if d > 0 */
static void scroll(d)
int d;
{
	if (d == 0)
		return;
	sdir = d > 0 ? 1 : -1;
	sstop = 0;
	scrollto(curpos() + d);
}

/* a window's worth of scrolling: the frame (or the window) less 2 lines */
static int pagestep()
{
	int n = (tall >= 0 ? items[tall].h : viewh) - 2 * fh;

	return n > fh ? n : fh;
}

/* a quarter of the frame (or the page part): a step of the wheel, an arrow */
static int stepsize()
{
	return (tall >= 0 ? items[tall].h : viewh) / 4;
}

/* the part of Archaic's scroll bar at row y */
static int barpart(y)
int y;
{
	int a, b, ey, eh;

	if (y < SBH)
		return B_UP;
	if (y >= viewh - SBH)
		return B_DN;
	if (!barpos(&a, &b, &ey, &eh))
		return 0;
	if (y < ey)
		return B_PGUP;
	if (y >= ey + eh)
		return B_PGDN;
	return B_DRAG;
}

/* what part p of the bar does, once */
static void baract(p)
int p;
{
	if (p == B_UP)
		scroll(-stepsize());
	else if (p == B_DN)
		scroll(stepsize());
	else if (p == B_PGUP)
		scroll(-pagestep());
	else if (p == B_PGDN)
		scroll(pagestep());
}

/* the elevator taken to row y: the page to the place it shows */
static void drag(y)
int y;
{
	int a, b, ey, eh;

	if (!barpos(&a, &b, &ey, &eh) || b - a - eh <= 0)
		return;
	if (y == by0)
		scrollto(bpos0);
	else
		scrollto((long)(y - bgrab - a) * maxpos() / (b - a - eh));
}

/* a button pressed on the bar at x, y */
static void barpress(x, y)
int x, y;
{
	int a, b, ey, eh;

	bpart = barpart(y);
	bticks = 0;
	bpx = x;
	bpy = by0 = y;
	if (bpart == B_DRAG) {
		barpos(&a, &b, &ey, &eh);
		bgrab = y - ey;
		bpos0 = curpos();
	} else
		baract(bpart);
	drawbar();
	g_flush();
}

/* the button let go at row y. A display with no E_MOVE (X10) moves the
 * elevator only here, as GEM did. */
static void barup(y)
int y;
{
	if (bpart == B_DRAG)
		drag(y);
	bpart = 0;
	drawbar();
	g_flush();
}

/* a part of the bar held down 1/10 s more: after 4/10 s, the arrows and
 * the shaft do it again, while the pointer stays on them */
static void bartick()
{
	if (bpart == B_DRAG || ++bticks < 4)
		return;
	if (bpx >= vieww && bpx < winw && barpart(bpy) == bpart)
		baract(bpart);
}

/* after a layout: keep oy inside the picture; when the frame's height
 * changed, slices of the new height, one starting at the top of the frame */
static void tallfix()
{
	Item *it;

	if (tall < 0)
		return;
	it = &items[tall];
	if (oy > it->ih - it->h)
		oy = it->ih - it->h;
	if (oy < 0)
		oy = 0;
	if (ssize != it->h) {
		ssize = it->h;
		sbase = oy % ssize;
	}
}

/* the status line while keys go to the page: the end of the box's text,
 * as WRP said and with the keys typed since (a password as stars) */
static void showkeys()
{
	long t = g_ms();

	sprintf(msg, "%s: %s_", pfoc == F_TEXT ? "Box" : pfoc == F_PASS ?
		"Password" : "Keys to the page", kecho);
	plen = 0;
	kwait = refreshon(t) ? waitleft(t) : -1;
	pinfo = 0;
	scopy(sline, msg, (int)sizeof sline);
	showstatus();
}

/* key k is on its way to the page: the status line shows it */
static void echo(k)
int k;
{
	int i, n = len(kecho);

	if (k == '\r') {		/* the form goes: a new page comes */
		kecho[0] = 0;
		return;
	}
	if (k == '\t') {		/* the next box: WRP says which */
		kecho[0] = 0;
		pfoc = F_ANY;
	} else if (k == '\b') {
		if (n > 0)
			kecho[n - 1] = 0;
	} else {
		if (n >= (int)sizeof kecho - 1) {
			for (i = 1; i < n; ++i)
				kecho[i - 1] = kecho[i];
			--n;
		}
		kecho[n] = pfoc == F_TEXT || pfoc == F_NONE ? k : '*';
		kecho[n + 1] = 0;
	}
	showkeys();
}

/* A key for the web page, with a WRP that takes keys as they are typed:
 * 1 if it goes there. Letters, Backspace and Tab go to WRP's /keys in
 * groups, with no new picture (sendkeys). Return goes with WRP's form,
 * for the new picture. Space and b scroll the frame while no box on the
 * page has the keyboard and no keys wait; the other control keys and
 * the arrows (E_SCROLL) stay here. */
static int pagekey(k)
int k;
{
	if (k == '\n')
		k = '\r';
	else if (k == 0177)
		k = '\b';
	if ((k == ' ' || k == 'b') && pfoc == F_NONE && kn == 0 && !kbusy)
		return 0;
	if (k != '\r' && k != '\b' && k != '\t' && (k < ' ' || k > 0377))
		return 0;
	if (kn >= KMAX) {
		say("Too many keys at once: wait for WRP");
		return 1;
	}
	kbuf[kn++] = k;
	if (k != '\r') {	/* Return: a new picture comes anyway */
		rdue = 1;
		klast = g_ms();
	}
	echo(k);
	return 1;
}

static void key(k)
int k;
{
	Item *it;
	int n;

	if (k == 'Q' - 64) {			/* Ctrl-Q */
		quit = stop = 1;
		return;
	}
	if (popup >= 0) {
		closepop();
		return;
	}
	if (k == 033) {
		if (loading) {
			stop = 1;
			say("Stopping");
		} else
			setfocus(-1);
		return;
	}
	if (k == '\t' && direct && focus >= 0) {
		setfocus(-1);		/* out of the address box: to the page */
		return;
	}
	if (k == '\t' && !direct) {
		nextfield();
		return;
	}
	if (focus < 0) {
		if ((k == '\r' || k == '\n') && nitems == 0)
			go(lurl, (char *)0);	/* no page yet: try again */
		else if (direct && pagekey(k))
			;
		else if (k == ' ' || k == 'F' - 64)
			scroll(pagestep());
		else if (k == 'b' || k == 'B' - 64)
			scroll(-pagestep());
		return;
	}
	it = &items[focus];
	n = len(it->val);
	if (k == '\b' || k == 0177) {
		if (n == 0)
			return;
		it->val[n - 1] = 0;
	} else if (k == 'U' - 64)
		it->val[0] = 0;
	else if (k == '\r' || k == '\n') {
		submit(it->form, -1);
		return;
	} else if (k >= ' ' && k < 0400 && n < MAXVAL - 1) {
		it->val[n] = k;
		it->val[n + 1] = 0;
	} else
		return;
	drawone(focus);
}

/* WRP's form on this page, or -1 */
static int wrpform()
{
	int f;

	for (f = 0; f < nforms && f < MAXFORM; ++f)
		if (wrpf[f])
			return f;
	return -1;
}

/* WRP's St (stop) button in form f, or -1. WRP takes a new picture of
 * the page as it is for St, and does not load the page again. */
static int stbutton(f)
int f;
{
	Item *b;
	int i;

	for (i = 0; i < nitems; ++i) {
		b = &items[i];
		if (b->type == I_BUTTON && b->form == f && b->name &&
			strieq(b->name, "Fn") && b->text && strieq(b->text, "St"))
			return i;
	}
	return -1;
}

/* a new choice in WRP's C menu: send the form now, with St, so that WRP
 * takes the picture again in those colors (and that dither). The next
 * pages keep the line. */
static void newsums();

static void newcol(it)
Item *it;
{
	char *v = opts[it->opt + it->sel].val;
	int i;

	ncol = atoin(v);
	if (ncol < 2 || ncol > 256)
		ncol = ncol < 2 ? 2 : 256;
	for (i = 0; v && v[i] && i < (int)sizeof(cval) - 1; ++i)
		cval[i] = v[i];
	cval[i] = 0;
	newsums();
	submit(it->form, stbutton(it->form));
}

static void click(x, y, b)
int x, y, b;
{
	Item *it;
	int i, j, old;

	if (popup >= 0) {
		i = popup;
		it = &items[i];
		old = it->sel;
		if (x >= px && x < px + pw && y > py && y < py + ph - 1) {
			j = (y - py - 1) / prow;
			if (j >= 0 && j < it->nopt && !opts[it->opt + j].dis)
				it->sel = j;
		}
		closepop();
		drawone(i);
		if (it->sel != old && !allset && iscmenu(it))
			newcol(it);
		else if (it->sel != old && !allset && isdmenu(it))
			submit(it->form, stbutton(it->form));
		return;
	}
	if (y >= viewh)
		return;
	if (bar && x >= vieww) {
		barpress(x, y);
		return;
	}
	if (b == 3) {
		scroll(y < viewh / 2 ? -pagestep() : pagestep());
		return;
	}
	i = hit(x, y + top);
	if (i < 0) {
		if (focus >= 0)
			setfocus(-1);
		return;
	}
	it = &items[i];
	switch (it->type) {
	case I_FIELD:
		if (isurl(it) && it->val[0] && x >= it->x + it->w - 2 - PAD - XW)
			it->val[0] = 0;		/* its clear button */
		setfocus(i);
		break;
	case I_BUTTON:
		if (it->form >= 0)
			submit(it->form, i);
		break;
	case I_SELECT:
		if (it->nopt > 0)
			openpop(i);
		break;
	case I_IMAGE:
		if (!it->href)
			break;
		if (it->ismap) {	/* the tall picture: rows of the whole page */
			if (oldpic)
				break;	/* WRP's next page comes: this map goes */
			/* no %.1500s: DEC C on VMS 5.5 prints nothing for
			 * a precision of 1023 or more */
			scopy(u, it->href, 1501);
			sprintf(u + len(u), "?%d,%ld", x - it->x,
				y + top - it->y + (i == tall ? oy : 0L));
			go(u, (char *)0);
			pclick = 1;
		} else
			go(it->href, (char *)0);
		break;
	case I_TEXT:
		if (it->href)
			go(it->href, (char *)0);
		break;
	}
}

static void event(e)
Event *e;
{
	switch (e->type) {
	case E_KEY:
		key(e->key);
		break;
	case E_DOWN:
		if (bpart)		/* its E_UP did not come */
			barup(bpy);
		click(e->x, e->y, e->key);
		break;
	case E_UP:
		if (bpart)
			barup(e->y);
		break;
	case E_MOVE:
		bpx = e->x;
		bpy = e->y;
		if (bpart == B_DRAG)
			drag(e->y);
		break;
	case E_EXPOSE:
		redraw(e->x, e->y, e->w, e->h);
		break;
	case E_SIZE:
		if (e->w == winw && e->h == winh)
			break;
		if (e->w != winw) {	/* WRP's picture again: see rewide */
			resz = 1;
			rest = g_ms();
		}
		winw = e->w;
		winh = e->h;
		vieww = bar ? winw - SBW : winw;
		viewh = winh - fh - 3;
		popup = -1;
		layout();
		tallfix();
		if (top > maxtop())
			top = maxtop();
		if (top < 0)
			top = 0;
		redraw(0, 0, winw, winh);
		break;
	case E_SCROLL:
		if (e->key == S_PAGE)
			scroll(e->y * pagestep());
		else if (e->key == S_STEP)
			scroll(e->y * stepsize());
		else if (e->key == S_TO)
			scrollto((long)e->y);
		else
			scroll(e->y);
		break;
	case E_QUIT:
		quit = stop = 1;
		break;
	}
}

/* the network is waiting: handle the user meanwhile. 1 = stop the load */
int ui_poll()
{
	static Event e;
	long t;

	spin();
	if (phase == H_WAIT && what[0]) {	/* WRP makes the page */
		t = now() - tphase;
		if (t != tshown) {
			tshown = t;
			sprintf(msg, "%.50s: waiting for %.60s, %ld s", what,
				http_host, t);
			say(msg);
		}
	}
	if (!headless)
		while (!stop && g_event(&e, 0))
			event(&e);
	return stop;
}

/* Rows of a picture that have come and are not on the screen yet: rows
 * ry0 up to ry1 - 1 of rim. A call that draws has a fixed cost (on a
 * 68030 Mac about 15 ms, and the status line 7 ms more): 44 calls for a
 * slice took longer than its pixels. So new rows wait, and go to the
 * screen ROWMS apart, with the progress. A display with no clock (the
 * 3B1, Idris) uses http.c's: on Idris that is a second apart. */
static Image *rim;
static int ry0, ry1;
static long rlast = -1;		/* the clock when rows were drawn last */
static int rdrawn;		/* rows went to the screen since it was set to 0 */
#define ROWMS 200

/* draw the rows that wait */
static void rowsdraw()
{
	Image *im = rim;
	Item *it;
	int i, a, f, y = ry0, n = ry1 - ry0;
	long p;

	rim = 0;
	if (!im || headless)
		return;
	for (i = 0; i < nitems; ++i) {
		it = &items[i];
		if (it->type != I_IMAGE || it->img < 0 || &imgs[it->img] != im ||
			i == tall)
			continue;
		a = it->y - top + y;
		drawimage(i, a, a + n);
		rdrawn = 1;
		if (popup >= 0 && a < py + ph && a + n > py)
			drawpop();
	}
	for (i = 0; tall >= 0 && i < NSLICE; ++i) {
		if (im != &slices[i].im)
			continue;
		p = items[tall].y - top + slices[i].y0 - oy + y;
		f = items[tall].y - top;	/* the frame's first row */
		/* only rows in the frame go to the screen (drawtall), and
		 * count as drawn: the slice ahead below the frame is not
		 * drawn (the frame ends M rows above the window's end) */
		if (p < viewh && p + n > 0 && p < f + items[tall].h && p + n > f) {
			a = p < 0 ? 0 : (int)p;
			drawtall(a, p + n < viewh ? (int)(p + n) : viewh);
			rdrawn = 1;
			if (popup >= 0 && a < py + ph && p + n > py)
				drawpop();
		}
	}
	g_flush();
}

/* rows y up to y + n - 1 of im have come */
void img_rows(im, y, n)
Image *im;
int y, n;
{
	long t, res;

	http_pump();
	YIELD;			/* the Mac: the other programs run too */
	if (headless) {
		progress();
		return;
	}
	if (rim && rim != im)
		rowsdraw();
	if (!rim) {
		rim = im;
		ry0 = y;
		ry1 = y + n;
	} else {
		if (y < ry0)
			ry0 = y;
		if (y + n > ry1)
			ry1 = y + n;
	}
	t = g_ms();
	if (t < 0)
		t = nowms(&res);	/* a display with no clock: http.c's */
	if (rlast >= 0 && t >= rlast && t - rlast < ROWMS)
		return;
	rlast = t;
	progress();
	rowsdraw();
}

static void imfree(im)
Image *im;
{
	if (im->bits)
		free((char *)im->bits);
	if (im->pal)
		free((char *)im->pal);
	if (rim == im)
		rim = 0;
#ifdef REMOTE
	if (!headless && im >= &slices[0].im && im <= &slices[NSLICE - 1].im && im->w)
		g_drop((int)((Slice *)im - slices));	/* im is its first member */
#endif
	im->bits = im->pal = 0;
	im->w = im->h = 0;
	im->kind = 0;
}

static void freeimgs()
{
	int i;

	for (i = 0; i < nimgs; ++i)
		imfree(&imgs[i]);
	nimgs = 0;
}

static void freeslices()
{
	Slice *s;

	for (s = slices; s < slices + NSLICE; ++s) {
		imfree(&s->im);
		s->state = 0;
	}
}

/* why http_open() failed, for the status line. When it could not
 * connect: to WRP (from WRP's page), or to that server */
static char *openerr()
{
	char *c = http_err[0] ? ": " : "";

	if (stop)
		return "Stopped";
	if (!http_noconn)
		return http_err;
	if (wrpform() >= 0)
		sprintf(emsg, "Unable to connect to WRP at %.60s:%d%s%.60s. Ensure WRP is up and running.",
			http_host, http_port, c, http_err);
	else
		sprintf(emsg, "Unable to connect to %.60s:%d%s%.60s", http_host,
			http_port, c, http_err);
	return emsg;
}

/* no page, and WRP did not answer: the box in the middle of the window
 * says so, the status line, and the terminal */
/* the first n keys for the page have gone */
static void dropkeys(n)
int n;
{
	int i;

	for (i = n; i < kn; ++i)
		kbuf[i - n] = kbuf[i];
	kn -= n;
}

/* n bytes of s (Latin-1) as UTF-8 in d, max bytes with the 0: WRP reads
 * the keys as UTF-8 */
static void utf8(d, s, n, max)
char *d, *s;
int n, max;
{
	int c, i, j = 0;

	for (i = 0; i < n && j < max - 2; ++i) {
		c = s[i] & 0377;
		if (c < 0200)
			d[j++] = c;
		else {
			d[j++] = 0300 | c >> 6;
			d[j++] = 0200 | (c & 077);
		}
	}
	d[j] = 0;
}

/* WRP's K field in form f (hidden with kb) */
static Item *kfield(f)
int f;
{
	Item *it;
	int i;

	for (i = 0; i < nitems; ++i) {
		it = &items[i];
		if ((it->type == I_FIELD || it->type == I_HIDDEN) &&
			it->form == f && it->name && strieq(it->name, "k") && it->val)
			return it;
	}
	return (Item *)0;
}

/* n keys to WRP's /keys: WRP types them into the page, with no new
 * picture. Its answer: what has the keyboard now, the box's text, and
 * "page new" when the keys started a new page (its picture comes: St). */
static void keysreq(ks, n)
char *ks;
int n;
{
	static char kv[2 * KMAX + 1], ans[400];
	char *p, *e;
	int c, f, m, r, newp = 0, nf = -1;

	utf8(kv, ks, n, (int)sizeof kv);
	scopy(q, "/keys?k=", MAXURL);
	url_enc(q, kv);
	url_join(base, q, u);
	ui_what("");			/* nothing on the status line */
	stop = 0;
	loading = kbusy = 1;
	r = http_open(u, (char *)0);
	if (r >= 0) {
		for (m = 0; m < (int)sizeof ans - 1 && (c = http_getc()) >= 0;)
			ans[m++] = c;
		ans[m] = 0;
		r = http_status;
		http_close();
	}
	loading = kbusy = 0;
	if (stop) {			/* WRP may have typed them */
		if (!pending)
			say("Stopped");
		return;
	}
	if (r < 0) {
		say(openerr());
		return;
	}
	if (r != 200 || !strnieq(http_type, "text/plain", 10)) {
		say("WRP did not take the keys");
		return;
	}
	for (p = ans; *p; p = *e ? e + 1 : e) {
		for (e = p; *e && *e != '\n'; ++e)
			;
		m = e - p;
		if (m > 0 && p[m - 1] == '\r')
			--m;
		if (m >= 6 && strnieq(p, "focus ", 6)) {
			c = p[m];
			p[m] = 0;
			nf = fkind(p + 6);
			p[m] = c;
		} else if (m >= 6 && strnieq(p, "value ", 6) && kn == 0) {
			p += 6;		/* the box's text: its end */
			m -= 6;
			if (m > (int)sizeof kecho - 1) {
				p += m - ((int)sizeof kecho - 1);
				m = (int)sizeof kecho - 1;
			}
			for (c = 0; c < m; ++c)
				kecho[c] = p[c];
			kecho[m] = 0;
		} else if (m == 8 && strnieq(p, "page new", 8))
			newp = 1;
	}
	if (nf >= 0)
		pfoc = nf;
	f = wrpform();
	if (newp && f >= 0) {
		submit(f, stbutton(f));
		return;
	}
	showkeys();
}

/* Send the keys for the page that wait. Up to a Return: they go with
 * WRP's form, as its K, for the new picture (k=keys%0D, as K and Rt). If
 * a load waits, the keys before the Return go first, then that load. */
static void sendkeys()
{
	static char ks[KMAX + 1];
	Item *it;
	int f = wrpform(), i, n;

	if (!direct || f < 0) {		/* not WRP's page now */
		kn = 0;
		return;
	}
	for (n = 0; n < kn && kbuf[n] != '\r'; ++n)
		;
	if (n < kn && !pending) {
		if ((it = kfield(f)) != 0)
			utf8(it->val, kbuf, n + 1, MAXVAL);
		dropkeys(n + 1);
		if (it) {
			submit(f, -1);
			it->val[0] = 0;
		}
		return;
	}
	for (i = 0; i < n; ++i)
		ks[i] = kbuf[i];
	dropkeys(n);
	if (n > 0)
		keysreq(ks, n);
}

static void nopage()
{
	scopy(nbwhy, stop ? "stopped" : http_err[0] ? http_err :
		"can't connect", (int)sizeof nbwhy);
	nbox = NB_FAIL;
	sprintf(msg, "Unable to connect to WRP at %.60s: %.80s. Return: try again",
		nbat, nbwhy);
	say(msg);
	if (!stop) {
		fprintf(stderr, "archaic: unable to connect to WRP at %s: %s\n",
			nbat, nbwhy);
		fprintf(stderr, "archaic: ensure WRP is up and running. To use another address: archaic HOST:PORT\n");
		fflush(stderr);
	}
	redraw(0, 0, winw, viewh);
}

/* the kind to ask for in black and white (k 0) or colors (1): 1 the small
 * one. In a trial, only pictures that are not drawn while they come (the
 * slices ahead) are of the kind on trial; the frame's slices are of the
 * kind in use, and do not wait for a slower one. With -t (no display)
 * all pictures count, and all are of the kind on trial. */
static int askkind(k)
int k;
{
	Choice *c = &chs[k];

	return c->trial && !headless && !ahead ? !c->small : c->small;
}

/* http_accept: the picture types Archaic takes. One that it takes but
 * does not want now has q=0.5: WRP sends the smallest picture of the
 * types with the highest q. ABM and AB8 are fast to decode; ABM3 is
 * small. In colors the small kind is the smaller one of AB8 and the GIF.
 * AB8 needs a display with colors. */
static void setaccept()
{
	int col = idepth == 8;

	switch (fopt) {
	case F_GIF:
		http_accept = "text/html, image/gif";
		return;
	case F_ABM:
		http_accept = "text/html, image/x-abm, image/gif";
		return;
	case F_AB3:
		http_accept = "text/html, image/x-abm3, image/gif";
		return;
	case F_AB8:
		http_accept = col ? "text/html, image/x-abm, image/x-ab8, image/gif;q=0.5" :
			"text/html, image/x-abm, image/gif";
		return;
	case F_SMALL:
		http_accept = col ? "text/html, image/x-abm, image/x-abm3, image/x-ab8, image/gif" :
			"text/html, image/x-abm, image/x-abm3, image/gif";
		return;
	}
	sprintf(acc, "text/html, image/x-abm, image/x-abm3%s%s, image/gif%s",
		askkind(0) ? "" : ";q=0.5", col ? ", image/x-ab8" : "",
		col && !askkind(1) ? ";q=0.5" : "");
	http_accept = acc;
}

/* New colors in C: the pictures are not the ones that were timed. Both
 * kinds are timed again from the next pictures (a trial comes after 2):
 * there is no test again, it would take long on a slow line. */
static void newsums()
{
	Choice *c;
	int k;

	for (k = 0; k < 2; ++k) {
		c = &chs[k];
		if (c->trial)		/* back to the kind in use */
			c->small = !c->small;
		c->trial = 0;
		c->t[0] = c->t[1] = c->r[0] = c->r[1] = 0;
		c->n[0] = c->n[1] = 0;
	}
	setaccept();
}

/* A clock in ms for the pictures' times: the display's, or with none
 * http.c's. *res: how far off it can be. */
static long ptime(res)
long *res;
{
	long t = g_ms();

	if (t < 0)
		return nowms(res);
	*res = 20;			/* the Mac's clock ticks 60 times a second */
	return t;
}

/* Is kind a's time for a byte, times pct / 100, less than kind b's? The
 * clock is off by res at most: with sure 1, a's time counts as longer by
 * what that can be over its pictures, and b's as shorter (a is less for
 * sure); with -1 the other way (a may be less); with 0 as they are.
 * pct is a multiple of 10, up to 1270: the products fit in 32 bits. */
static int lesstime(c, a, b, pct, sure, res)
Choice *c;
int a, b, pct, sure;
long res;
{
	long ta = c->t[a] + sure * (res * (c->n[a] + 1) / 4);
	long tb = c->t[b] - sure * (res * (c->n[b] + 1) / 4);
	long ra = c->r[a], rb = c->r[b];

	if (tb <= 0)
		return 0;
	if (ta < 0)
		ta = 0;
	while (ta >= 4096 || tb >= 4096) {	/* the products fit in a long */
		ta >>= 1;
		tb >>= 1;
	}
	while (ra >= 4096 || rb >= 4096) {
		ra >>= 1;
		rb >>= 1;
	}
	if (ra < 1)
		ra = 1;
	if (rb < 1)
		rb = 1;
	return ta * rb * (pct / 10) < tb * ra * 10;
}

/* ms milliseconds for the status line: as "2.1 s", or "40 ms" if it is
 * less than a second, or "under 1 ms" */
static void mstext(ms, s)
long ms;
char *s;
{
	if (ms < 1)
		sprintf(s, "under 1 ms");
	else if (ms < 1000)
		sprintf(s, "%ld ms", ms);
	else
		sprintf(s, "%ld.%ld s", ms / 1000, ms % 1000 / 100);
}

/* The note that waits goes to WRP now, in a request of its own, with no
 * status line. Only a WRP that has the picture test takes it (wrptest);
 * with another one the note goes with the next request. */
static void sendnote()
{
	static char nu[MAXURL], w0[60];

	notenow = 0;
	if (!wrptest || !http_note)
		return;
	scopy(w0, what, (int)sizeof w0);
	what[0] = 0;
	url_join(wrpu, "archaic-test", nu);
	http_open(nu, (char *)0);
	http_close();
	scopy(what, w0, (int)sizeof what);
}

/* Kind i's time for 10 KB of the fast type, for the status line */
static void ktime(c, i, s)
Choice *c;
int i;
char *s;
{
	long t = c->t[i], r = c->r[i];

	while (t >= 0x20000L) {		/* t * 10240 fits in a long */
		t >>= 1;
		r >>= 1;
	}
	if (r < 1)
		r = 1;
	mstext(t * 10240 / r, s);
}

/* The picture im came whole, ms after the answer's header (the clock is
 * off by res at most): count it, and choose the kind to ask for next.
 * The time before the header (the connect, the request, WRP's work) is
 * the same for both kinds, and not counted: for small pictures it would
 * be most of the time, and hide what the kind does.
 *
 * Pictures of the two kinds are not the same pictures, so their times
 * are counted for a byte of the fast type: WRP says how long a small
 * picture is in the fast type (http_fast). At the start, and from time
 * to time, Archaic tries the other kind for NTRY pictures (more, up to
 * NTRYMAX, while a coarse clock can't tell). In a trial only the slices
 * ahead are of the kind on trial (askkind()). The other kind takes over
 * when its time is 10% less. If not, the next trial comes after twice as
 * many pictures (GAP0 up to GAPMAX), and after GAPCLEAR at least when
 * the other kind took 2 times as long. When the kind in use takes less
 * than 1/10 s a picture, there is nothing to win: no trial.
 *
 * WRP's log gets a note of each trial: its start, and how it ended, with
 * the two kinds' times for 10 KB of the fast type ("pictures in black
 * and white: now ABM3 (2.1 s for 10 KB, ABM 3.4 s); fast ..."); with -v
 * the sums go to stderr. The status line shows no trial: it shows each
 * slice that came, with its type, size and speed (sliceline()). */
static void choice(im, ms, res)
Image *im;
long ms, res;
{
	static char *kind[] = { "black and white", "colors" };
	static char ta[16], tb[16];
	Choice *c;
	long r = http_fast > 0 ? http_fast : http_len;
	int k, a, m, o, i, both, win;

	if (im->kind == P_ABM || im->kind == P_AB3)
		k = 0;
	else if ((im->kind == P_AB8 || im->kind == P_GIF) && im->depth == 8)
		k = 1;
	else
		return;
	if (fopt != F_AUTO || ms < 0 || r < 1024)
		return;
	c = &chs[k];
	a = askkind(k);			/* the kind this picture was asked as */
	m = c->small;			/* the kind in use, or on trial */
	o = !m;
	/* the fast type was the smallest: this picture is the same in both kinds */
	both = a && (im->kind == P_ABM || im->kind == P_AB8);
	for (i = 0; i < 2; ++i)
		if (i == a || both) {
			if (c->n[i] >= 16) {	/* older pictures count less */
				c->t[i] /= 2;
				c->r[i] /= 2;
				c->n[i] /= 2;
			}
			c->t[i] += ms;
			c->r[i] += r;
			++c->n[i];
		}
	if (c->n[m] < NTRY)
		return;
	if (c->n[o] < NTRY || (!c->trial && --c->left <= 0)) {
		if (!c->trial && c->t[m] < 100L * c->n[m]) {
			c->left = c->gap;	/* nothing to win: no trial */
			return;
		}
		if (c->n[o] >= NTRY) {		/* not the first trial: */
			c->t[o] = c->r[o] = 0;	/*  what is known is old */
			c->n[o] = 0;
		}
		c->small = o;			/* try the other kind */
		c->trial = 1;
		setaccept();
		sprintf(pnote, "pictures in %s: trial of %s starts (%s is in use)",
			kind[k], kindname[k][o], kindname[k][m]);
		http_note = pnote;
		return;
	}
	if (!c->trial)
		return;
	/* m is on trial, o is the kind in use */
	if (c->t[o] < 100L * c->n[o])
		win = 0;			/* nothing to win */
	else if (lesstime(c, m, o, 110, 1, res))
		win = 1;
	else if (c->n[m] < NTRYMAX && lesstime(c, m, o, 110, -1, res))
		return;				/* the clock can't tell yet */
	else
		win = lesstime(c, m, o, 110, 0, res);
	c->trial = 0;
	if (verbose) {
		fprintf(stderr, "archaic: pictures in %s: fast %ld ms for %ld KB, small %ld ms for %ld KB\n",
			kind[k], c->t[0], (c->r[0] + 512) / 1024, c->t[1],
			(c->r[1] + 512) / 1024);
		fflush(stderr);
	}
	if (win)
		c->gap = GAP0;
	else {
		c->gap = c->gap >= GAPMAX / 2 ? GAPMAX :
			c->gap < GAP0 ? GAP0 : 2 * c->gap;
		if (c->gap < GAPCLEAR && lesstime(c, o, m, 200, 0, res))
			c->gap = GAPCLEAR;
		c->small = o;
		setaccept();
	}
	c->left = c->gap;
	i = c->small;			/* the kind from now on */
	ktime(c, i, ta);
	ktime(c, !i, tb);
	sprintf(pnote, "pictures in %s: %s %s (%s for 10 KB, %s %s); fast %ld ms for %ld KB, small %ld ms for %ld KB",
		kind[k], win ? "now" : "still", kindname[k][i], ta, kindname[k][!i],
		tb, c->t[0], (c->r[0] + 512) / 1024, c->t[1], (c->r[1] + 512) / 1024);
	http_note = pnote;
	notenow = 1;
}

/* A picture's load is over: its last rows go to the screen. If it came
 * whole (r: pic_load() said 0), its time since t0 (when its header was
 * here, and rdrawn was set to 0) is counted (choice). Not if rows of it
 * went to the screen meanwhile: drawing takes time that the slices which
 * come ahead do not have, and the first trial would have it in one kind
 * only. So of a page's slices, the ones that come ahead are counted. */
static void picdone(im, r, t0)
Image *im;
int r;
long t0;
{
	long res, t;

	if (rim)
		rowsdraw();
	http_sync();			/* http_got: all that the decoder took */
	if (r != 0 || stop || rdrawn || http_len <= 0 || http_got + 16 < http_len)
		return;
	t = ptime(&res);
	choice(im, t - t0, res);
}

/* a picture type's name for the status line: P_AB8 is "AB8" */
static char *ptname(kind)
int kind;
{
	static char *pn[] = { "", "GIF", "ABM", "ABM3", "AB8" };

	return pn[kind > 0 && kind < 5 ? kind : 0];
}

/* The type of the page's pictures, for its last status line: ", AB8"
 * (the slice in the frame, or the first picture), or "" with none */
static char *pagetype()
{
	static char t[12];
	int i, k = 0;

	for (i = 0; tall >= 0 && !k && i < NSLICE; ++i)
		if (slices[i].state == 2)
			k = slices[i].im.kind;
	for (i = 0; !k && i < nimgs; ++i)
		k = imgs[i].kind;
	t[0] = 0;
	if (ptname(k)[0])
		sprintf(t, ", %s", ptname(k));
	return t;
}

/* The status line of a slice that has come, into msg: part k of m, its
 * type, its size (len bytes), the time from the answer's header to its
 * last row (ms), and the bytes a second that makes:
 * "Picture part 3 of 9: ABM3, 5 KB in 2.7 s, 1.9 KB/s" */
static void sliceline(k, m, kind, len, ms)
long k, m, len, ms;
int kind;
{
	static char tt[16], sp[24];
	long v;

	mstext(ms, tt);
	sp[0] = 0;
	if (ms > 0 && len < 2000000L) {
		v = len * 1000 / ms;
		if (v >= 1048576L)
			sprintf(sp, ", %ld.%ld MB/s", v / 1048576L,
				v % 1048576L * 10 / 1048576L);
		else if (v >= 102400L)
			sprintf(sp, ", %ld KB/s", v / 1024);
		else if (v >= 1024)
			sprintf(sp, ", %ld.%ld KB/s", v / 1024, v % 1024 * 10 / 1024);
		else
			sprintf(sp, ", %ld bytes/s", v);
	}
	sprintf(msg, "Picture part %ld of %ld: %s, %s in %s%s", k, m, ptname(kind),
		bytes(len), tt, sp);
}

/* picture k of the n on the page: item i */
static void loadimg(i, k, n)
int i, k, n;
{
	Item *it = &items[i];
	Image *im = &imgs[it->img];
	long t0, res;
	int r;

	url_join(base, it->text, u);
	if (n > 1)
		sprintf(what, "Picture %d of %d", k, n);
	else
		scopy(what, "Picture", (int)sizeof what);
	if (http_open(u, (char *)0) < 0) {
		say(openerr());
		return;
	}
	t0 = ptime(&res);
	rdrawn = 0;
	if (http_status != 200) {
		sprintf(msg, "Picture: HTTP %d", http_status);
		say(msg);
		http_close();
		return;
	}
	im->depth = idepth;
	r = pic_load(im);
	picdone(im, r, t0);
	if (r == 0)
		progress();
	else if (!stop) {
		sprintf(msg, "Picture: can't show %s", http_type[0] ? http_type : "it");
		say(msg);
	}
	lbytes += http_got;
	http_close();
	if (notenow)
		sendnote();
	if (im->w > 0 && (im->w != it->w || im->h != it->h)) {
		layout();
		redraw(0, 0, winw, winh);
	}
}

#ifdef REMOTE
/* The picture that comes goes on to the display, for its slot s (the
 * slice at page row y0): the display decodes it, shows its rows, and
 * counts its bytes in a bar of its own. The status line names it. */
static int rslice(s, y0, im)
int s;
long y0;
Image *im;
{
	int r;

	rbar = http_len > 0;
	progress();
	if (rbar)
		g_gauge(sright() - pbarw(), viewh + 3, pbarw(), fh - 2);
	r = g_slice(s, y0, im);
	rbar = 0;
	return r;
}
#endif

/* the slice k of the tall picture: page rows *a up to *b; 0 if none */
static int srows(k, a, b)
long k, *a, *b;
{
	*a = sbase + k * ssize;
	*b = *a + ssize;
	if (*a < 0)
		*a = 0;
	if (*b > items[tall].ih)
		*b = items[tall].ih;
	return *b > *a;
}

/* the slice that has page row r */
static long sk(r)
long r;
{
	return r < sbase ? -1L : (r - sbase) / ssize;
}

/* is slot i the slice k? */
static int sis(i, k)
int i;
long k;
{
	long a, b;

	return slices[i].state == 2 && srows(k, &a, &b) &&
		slices[i].y0 == a && slices[i].y0 + slices[i].im.h == b;
}

/* 1 if a slice that the frame shows is not here */
static int sneed()
{
	long a, b, k, k1;
	int j;

	if (tall < 0 || ssize <= 0)
		return 0;
	k1 = sk(oy + items[tall].h - 1);
	for (k = sk(oy); k <= k1; ++k) {
		if (!srows(k, &a, &b))
			continue;
		for (j = 0; j < NSLICE && !sis(j, k); ++j)
			;
		if (j == NSLICE)
			return 1;
	}
	return 0;
}

/* how far slot i is from the frame (0: it shows in it) */
static long sdist(i)
int i;
{
	Slice *s = &slices[i];
	long e = oy + items[tall].h;

	if (s->y0 >= e)
		return s->y0 - e + 1;
	if (s->y0 + s->im.h <= oy)
		return oy - s->y0 - s->im.h + 1;
	return 0;
}

/* get page rows a up to b of the tall picture into slot i */
static void getslice(i, a, b)
int i;
long a, b;
{
	Slice *s = &slices[i];
	int n, c, r, ok = 0, was = spinon, info = pinfo;
	long k, m, t0, res, ms = 0, blen = 0;

	if (!quiet)
		spinto(1);
	imfree(&s->im);
	s->im.depth = idepth;
	s->y0 = a;
	s->state = 1;
	k = sk(a) - sk(0L) + 1;
	m = sk((long)items[tall].ih - 1) - sk(0L) + 1;
	sprintf(what, quiet ? "Picture part %ld of %ld (ahead)" :
		"Picture part %ld of %ld", k, m);
	url_join(base, items[tall].text, surl);
	for (n = 0; surl[n] && surl[n] != '?'; ++n)
		;
	c = surl[n] ? '&' : '?';
	n = len(surl);
	scopy(ssave, sline, (int)sizeof ssave);
	loading = 1;
	ahead = quiet;		/* a slice ahead: the kind on trial (askkind) */
	setaccept();
	if (n > MAXURL - 30)
		say("Picture: the address is too long");
	else {
		sprintf(surl + n, "%cy=%ld&h=%ld", c, a, b - a);
		if (http_open(surl, (char *)0) < 0)
			say(openerr());
		else {
			t0 = ptime(&res);
			rdrawn = 0;
			r = -1;
			if (http_status == 200) {
#ifdef REMOTE
				if (!headless)
					r = rslice(i, a, &s->im);
				else
#endif
				r = pic_load(&s->im);
				picdone(&s->im, r, t0);
				ms = ptime(&res) - t0;
				blen = http_len;
			}
			if (http_status != 200) {
				sprintf(msg, "Picture: HTTP %d", http_status);
				say(msg);
			} else if (r == -2) {		/* REMOTE: see g_slice */
				sprintf(msg, "Picture: this display takes only ABM, not %.40s. Use a newer WRP",
					http_type);
				say(msg);
			} else if (r == -3)
				say("Picture: the terminal has no memory for it. Make the window smaller");
			else if (r < 0) {
				if (!stop)
					say("Picture: can't show the slice");
			} else if (s->im.h != b - a)	/* the server ignored y and h */
				say("Picture: WRP did not send the rows asked for");
			else {
				ok = 1;
				lbytes += http_got;
				progress();	/* all of it */
			}
			http_close();
			if (notenow)
				sendnote();
		}
	}
	loading = ahead = 0;
	setaccept();
	spinto(was);
	if (ok && !stop) {
		s->state = 2;
		if (info) {		/* this slice's type, size and speed */
			sliceline(k, m, s->im.kind, blen, ms);
			say(msg);
			pinfo = 1;
		} else
			say(ssave);
		return;
	}
	imfree(&s->im);
	s->state = 0;
	if (!pending)		/* Esc, or an error: wait for a scroll */
		sstop = 1;
	if (stop && !pending)
		say("Stopped");
}

/* get one slice: one the frame shows that is missing, else (nb, the
 * ones nearby) the next one below or above. 1 if it got one, or tried.
 * (Not "near": Microsoft's C for NT still has it as a word of its own.) */
static int slicework(nb)
int nb;
{
	static long want[4];
	long a, b, k0, k1;
	int i, j, k, n, v, best;

	if (tall < 0 || ssize <= 0 || sstop)
		return 0;
	k0 = sk(oy);
	k1 = sk(oy + items[tall].h - 1);
	n = 0;
	want[n++] = k0;
	if (k1 != k0)
		want[n++] = k1;
	v = n;			/* want[0] up to want[v - 1] are in the frame */
	if (nb) {
		want[n++] = sdir > 0 ? k1 + 1 : k0 - 1;
		want[n++] = sdir > 0 ? k0 - 1 : k1 + 1;
	}
	for (i = 0; i < n; ++i) {
		if (!srows(want[i], &a, &b))
			continue;
		for (j = 0; j < NSLICE && !sis(j, want[i]); ++j)
			;
		if (j < NSLICE)
			continue;	/* here */
		/* a slot: an empty one, else the farthest one not wanted */
		best = -1;
		for (j = 0; j < NSLICE; ++j) {
			if (!slices[j].state) {
				best = j;
				break;
			}
			for (k = 0; k < n && !sis(j, want[k]); ++k)
				;
			if (k == n && (best < 0 || sdist(j) > sdist(best)))
				best = j;
		}
		if (best < 0)
			return 0;
		quiet = i >= v;
		getslice(best, a, b);
		quiet = 0;
		return 1;
	}
	return 0;
}

/* the address in WRP's form (the page WRP shows), or "" */
static char *wrpurl()
{
	Item *it;
	int i;

	for (i = 0; i < nitems; ++i) {
		it = &items[i];
		if (isurl(it) && it->val)
			return it->val;
	}
	return empty;
}

/* WRP's ISMAP picture on a page with WRP's form. It is the tall picture
 * if it is higher than its frame: load() sees after the layout. */
static void findtall()
{
	Item *it;
	int f, i;

	tall = -1;
	f = wrpform();
	if (f < 0)
		return;
	for (i = 0; i < nitems; ++i) {
		it = &items[i];
		if (it->type == I_IMAGE && it->ismap && it->href && it->iw > 0 &&
			it->ih > 0) {
			tall = i;
			return;
		}
	}
}

/* v * a / b, for page rows: no long overflows */
static long lscale(v, a, b)
long v, a, b;
{
	while (a > 30000L || b > 30000L) {
		a >>= 1;
		b >>= 1;
	}
	return b > 0 ? v / b * a + v % b * a / b : v;
}

/* the width of WRP's picture on this page, or 0 */
static int picw()
{
	Item *it;
	int i;

	for (i = 0; i < nitems; ++i) {
		it = &items[i];
		if (it->type == I_IMAGE && it->ismap && it->href)
			return it->iw > 0 ? it->iw :
				it->img >= 0 ? imgs[it->img].w : 0;
	}
	return 0;
}

/* The window's width changed: once it has stayed the same for 0.4 s
 * (with no clock: at once), and WRP's picture is not as wide as the
 * window, send WRP's form with St and the new width. 1 if it did. */
static int rewide()
{
	long t = g_ms();
	int f, w, h, pw;

	if (t >= 0 && t >= rest && t - rest < 400)
		return 0;
	resz = 0;
	f = wrpform();
	pw = picw();
	if (f < 0 || pw <= 0)
		return 0;
	picsize(&w, &h);
	if (w >= pw - 1 && w <= pw + 1)
		return 0;	/* as wide (WRP's zoom may round it) */
	submit(f, stbutton(f));
	pwide = 1;
	return 1;
}

/* Keys went to the page, and then none for rsec seconds (-r): WRP's
 * picture again (St), so that it shows the typed text and what the page
 * did with it (a list of suggestions). Not in a password box, and not
 * where the display has no clock (the 3B1, Idris: the slow ones). load()
 * sets rsec to 0 when such a picture took longer than rsec. Meanwhile
 * the wait bar's blocks go out, a block a second. 1 if it asked for it. */
static int refresh()
{
	long t = g_ms();
	int f = wrpform(), n;

	if (f < 0 || !refreshon(t)) {
		rdue = 0;
		if (kwait >= 0) {	/* no new picture: no wait bar */
			kwait = -1;
			drawstatus();
			g_flush();
		}
		return 0;
	}
	if (kn > 0 || kbusy || pending)
		return 0;
	n = waitleft(t);
	if (kwait >= 0 && n != kwait) {	/* a block goes out */
		kwait = n;
		drawwait(0);
		g_flush();
	}
	if (n > 0)
		return 0;
	rdue = 0;
	submit(f, stbutton(f));
	prefr = 1;
	return 1;
}

/* Has the page (n bytes at p) a form? */
static int hasform(p, n)
char *p;
int n;
{
	int i;

	for (i = 0; i + 5 <= n; ++i)
		if (p[i] == '<' && strnieq(p + i, "<form", 5))
			return 1;
	return 0;
}

/* the first line of the page that has text, less its tags: the status
 * line for an error from WRP */
static void errline(p, n)
char *p;
int n;
{
	int i, c, k, tag = 0;

	scopy(msg, "WRP: ", (int)sizeof msg);
	k = len(msg);
	for (i = 0; i < n && k < 130; ++i) {
		c = p[i] & 0377;
		if (c == '<')
			tag = 1;
		else if (tag) {
			if (c == '>')
				tag = 0;
		} else if (c == '\n' || c == '\r') {
			if (k > 5)
				break;
		} else if (c == ' ' || c == '\t') {
			if (k > 5 && msg[k - 1] != ' ')
				msg[k++] = ' ';
		} else if (c > ' ' && c < 0177)
			msg[k++] = c;
	}
	while (k > 5 && msg[k - 1] == ' ')
		--k;
	msg[k] = 0;
	if (k == 5)
		scopy(msg + 5, "an answer with no page", (int)sizeof msg - 5);
}

/* the window's title: the page's title. WRP's page is titled WRP and
 * the page's address: there the window says the address. With no page
 * (or no title): Archaic. The version is on the status line. */
static char *wintitle()
{
	char *s = title;

	if (wrpform() >= 0 && strnieq(title, "WRP", 3) &&
		(title[3] == 0 || title[3] == ' '))
		s = title[3] ? title + 4 : "";
	return *s ? s : "Archaic";
}

static void load(url, post)
char *url, *post;
{
	Item *it;
	static char fname[40];
	static char fval[MAXVAL];
	int i, n, c, k, nk, fromwrp = wrpform() >= 0, byclick = pclick;
	int byresize = pwide, byrefr = prefr;
	char *done = note;	/* the last status line, if not the usual one */
	static char ksave[sizeof kecho];
	long oldh, tr = g_ms(), t;

	pclick = pwide = prefr = 0;
	rdue = 0;		/* the new picture has the keys typed so far */
	note = 0;
	scopy(lurl, url, MAXURL);
	scopy(nbat, url, 60);	/* until ui_note() has its host and port */
	if (post)
		scopy(lbody, post, MAXURL);
	loading = 1;
	oldpic = fromwrp;
	spinto(1);
	stop = 0;
	t0 = now();
	lbytes = 0;
	scopy(what, "Page", (int)sizeof what);
	if (http_open(lurl, post ? lbody : (char *)0) < 0) {
		if (stop && pending)	/* the next load is waiting */
			goto out;
		if (nitems == 0)	/* no page: nothing to click */
			nopage();
		else
			say(openerr());
		goto out;
	}
	if (strnieq(http_type, "image/", 6) && fromwrp) {
		sprintf(msg, "Not shown: a picture (%.60s)", http_type);
		say(msg);		/* WRP's page stays */
		http_close();
		goto out;
	} else if (strnieq(http_type, "image/", 6)) {
		/* a picture alone: a page with just that picture */
		http_close();
		sprintf(page, "<TITLE>%.150s</TITLE><IMG SRC=\"", http_url);
		scopy(page + len(page), http_url, 1501);	/* no %.1500s: */
		scopy(page + len(page), "\">", 3);	/*  see I_IMAGE in click() */
		n = len(page);
	} else if (http_type[0] && !strnieq(http_type, "text/", 5)) {
		sprintf(msg, "Not shown: %.60s (HTTP %d)", http_type, http_status);
		say(msg);
		http_close();
		goto out;
	} else {
		n = 0;
		while ((c = http_getc()) >= 0) {
			if (n < MAXPAGE)
				page[n++] = c;
			if ((http_got & 255) == 0)
				progress();
		}
		progress();
		lbytes += http_got;
		http_close();
		if (stop) {
			if (!pending)
				say(http_err[0] ? http_err : "Stopped");
			goto out;
		}
		page[n] = 0;
		/* WRP's error: its page stays. After a click on an old
		 * picture, WRP's new picture comes (St). */
		if (fromwrp && !hasform(page, n)) {
			errline(page, n);
			say(msg);
			if (byclick && wrpform() >= 0) {
				submit(wrpform(), stbutton(wrpform()));
				note = "The picture was old: here is WRP's new one. Click again.";
			}
			goto out;
		}
	}
	/* the new page */
	fname[0] = fval[0] = 0;
	if (focus >= 0 && items[focus].name) {
		scopy(fname, items[focus].name, (int)sizeof fname);
		if (items[focus].val)
			scopy(fval, items[focus].val, MAXVAL);
	}
	oldh = tall >= 0 ? (long)items[tall].ih : 0L;
	scopy(spage, wrpurl(), MAXURL);
	scopy(base, http_url, MAXURL);
	focus = popup = pressed = -1;
	top = 0;
	tall = -1;
	freeimgs();
	freeslices();
	nbox = 0;
	if (html_parse(page, n) < 0)
		say("The page is too big: only its start is shown");
	oldpic = 0;
	for (i = 0; i < nitems; ++i)
		if (items[i].type == I_IMAGE && nimgs < MAXIMG)
			items[i].img = nimgs++;
	scopy(ksave, kecho, (int)sizeof ksave);
	wrpforms();
	if (byrefr)		/* the same box: its text stays on the status line */
		scopy(kecho, ksave, (int)sizeof kecho);
	if (!headless)
		g_title(wintitle());
	findtall();
	layout();
#ifdef REMOTE
	/* the display keeps the picture, and gets it as slices: also a
	 * picture that fits */
	if (headless)
#endif
	if (tall >= 0 && items[tall].ih <= items[tall].h) {
		tall = -1;	/* it fits: an ordinary picture */
		layout();
	}
	if (tall < 0 || !spage[0] || !strieq(spage, wrpurl()))
		oy = 0;		/* a new page: its top. The same page: stay */
	else if (byresize && oldh > 0)	/* in proportion: it is wider */
		oy = lscale(oy, (long)items[tall].ih, oldh);
	ssize = 0;
	sstop = 0;
	tallfix();
	/* the field that had the keyboard keeps it. Not with keys straight
	 * to the page (direct): after Go, the keys go to the new page */
	for (i = 0; fname[0] && (!direct || byresize) && i < nitems; ++i) {
		it = &items[i];
		if (it->type == I_FIELD && it->name && strieq(it->name, fname)) {
			focus = i;
			if (byresize && it->val)	/* keep what was typed */
				scopy(it->val, fval, MAXVAL);
			break;
		}
	}
	redraw(0, 0, winw, winh);
	for (i = nk = 0; i < nitems; ++i)
		if (items[i].type == I_IMAGE && items[i].img >= 0 && i != tall)
			++nk;
	for (i = k = 0; i < nitems && !stop; ++i)
		if (items[i].type == I_IMAGE && items[i].img >= 0 && i != tall)
			loadimg(i, ++k, nk);
	while (!stop && slicework(0))	/* the frame of the tall picture */
		;
	if (stop) {
		if (!pending)
			say("Stopped");
		goto out;
	}
	if (byrefr && direct)
		showkeys();
	else if (done)
		say(done);
	else {
		sprintf(msg, "%ld s, %s%s  %.150s", now() - t0, bytes(lbytes),
			pagetype(), base);
		say(msg);
		pinfo = 1;
	}
	/* too slow to come while the user types: no more of them */
	if (byrefr && tr >= 0 && (t = g_ms()) >= tr && t - tr > rsec * 1000L) {
		sprintf(msg, "The picture took %ld s: no new pictures while you type",
			(t - tr + 500) / 1000);
		say(msg);
		rsec = 0;
	}
out:
	if (nbox && nbox != NB_FAIL && !pending) {	/* WRP's answer: no page */
		nbox = 0;
		redraw(0, 0, winw, viewh);
	}
	loading = 0;
	oldpic = 0;
	spinto(0);
	if (pressed >= 0) {
		i = pressed;
		pressed = -1;
		drawone(i);
	}
}

static unsigned long sum(im)
Image *im;
{
	unsigned long s = 0;
	long i, n;

	if (!im->bits)
		return 0;
	n = (long)im->bpl * im->h;
	for (i = 0; i < n; ++i)
		s = (s * 31 + im->bits[i]) & 0xffffffffL;
	for (i = 0; im->depth == 8 && im->pal && i < 768; ++i)
		s = (s * 31 + im->pal[i]) & 0xffffffffL;
	return s;
}

/* -t: what the page is made of */
static void dump()
{
	static char *tn[] = { "?", "text", "br", "para", "field", "button",
		"hidden", "select", "image" };
	static char *kn[] = { "none", "gif", "abm", "abm3", "ab8", "?" };
	Item *it;
	Image *im;
	Slice *s;
	Opt *o;
	int i, j;

	printf("page %s\n", base);
	printf("title \"%s\", %d items, %d forms; status: %s\n", title, nitems,
		nforms, sline);
	for (i = 0; i < nforms; ++i)
		printf("form %d: %s \"%s\"\n", i, forms[i].post ? "POST" : "GET",
			forms[i].action);
	for (i = 0; i < nitems; ++i) {
		it = &items[i];
		printf("%3d %-6s %3d %3d %3d %3d", i, tn[it->type], it->x, it->y,
			it->w, it->h);
		if (it->form >= 0)
			printf(" f%d", it->form);
		if (it->name)
			printf(" %s", it->name);
		if (it->val)
			printf(" =\"%s\"", it->val);
		if (it->type == I_TEXT || it->type == I_BUTTON || it->type == I_IMAGE)
			printf(" \"%s\"", it->text);
		if (icon(it) || lpict(it))
			printf(" icon");
		if (it->type == I_SELECT) {
			printf(" sel %d:", it->sel);
			for (j = 0; j < it->nopt; ++j) {
				o = &opts[it->opt + j];
				printf(" %s%s=%s", o->dis ? "-" : "", o->val, o->text);
			}
		}
		if (it->href)
			printf(" href=%s", it->href);
		if (it->ismap)
			printf(" ismap");
		if (i == tall) {	/* the slice at the top of the frame */
			for (j = 0; j < NSLICE; ++j) {
				s = &slices[j];
				if (s->state == 2 && s->y0 <= oy && oy < s->y0 + s->im.h)
					printf(" got %dx%d %s sum %08lx%s", s->im.w, s->im.h,
						kn[s->im.kind < 5 ? s->im.kind : 5], sum(&s->im),
						s->im.depth == 8 ? " colors" : "");
			}
			printf(" tall %dx%d at %ld", it->iw, it->ih, oy);
		} else if (it->type == I_IMAGE && it->img >= 0) {
			im = &imgs[it->img];
			printf(" got %dx%d %s sum %08lx%s", im->w, im->h,
				kn[im->kind < 5 ? im->kind : 5], sum(im),
				im->depth == 8 ? " colors" : "");
		}
		printf("\n");
	}
	fflush(stdout);
}

static void writepbm()
{
	FILE *f;
	Image *im = 0;
	long n;
	int i, c;

	for (i = 0; i < nimgs && !im; ++i)
		if (imgs[i].bits)
			im = &imgs[i];
	for (i = 0; i < NSLICE && !im; ++i)	/* the tall picture's first slice */
		if (slices[i].state == 2 && slices[i].y0 <= oy &&
			oy < slices[i].y0 + slices[i].im.h)
			im = &slices[i].im;
	if (!im) {
		fprintf(stderr, "archaic: no picture for %s\n", pbm);
		return;
	}
#ifdef MSDOS
#define WBIN
#endif
#ifdef _WIN32
#define WBIN
#endif
#ifdef __OS2__
#define WBIN
#endif
#ifdef WBIN
	f = fopen(pbm, "wb");
#else
	f = fopen(pbm, "w");
#endif
	if (!f) {
		fprintf(stderr, "archaic: can't write %s\n", pbm);
		return;
	}
	if (im->depth == 8 && im->pal) {
		fprintf(f, "P6\n%d %d\n255\n", im->w, im->h);
		for (n = 0; n < (long)im->bpl * im->h; ++n) {
			c = im->bits[n] * 3;
			putc(im->pal[c], f);
			putc(im->pal[c + 1], f);
			putc(im->pal[c + 2], f);
		}
	} else {
		fprintf(f, "P4\n%d %d\n", im->w, im->h);
		fwrite((char *)im->bits, 1, (int)((long)im->bpl * im->h), f);
	}
	fclose(f);
}

/* the display's colors, in words */
static char *cname(n)
long n;
{
	if (n <= 2)
		return "black and white";
	if (n >= 1L << 24)
		return "millions of colors";
	if (n > 256)
		return "thousands of colors";
	sprintf(nb, "%ld colors", n);
	return nb;
}

/* The update (update.c), once a run: WRP's first page is here, and there
 * is nothing else to do. The question is quiet; the status line says
 * only what the user needs: a newer Archaic is out, or installed, or an
 * install failed (the terminal too). A click stops it: it tries again
 * later, up to 3 times. Esc stops it for this run. */
static void autoupd()
{
	int r, info = pinfo;

	scopy(ssave, sline, (int)sizeof ssave);
	loading = 1;
	r = upd_run(wrpu, prog);
	loading = 0;
	if (r == U_STOP && pending && --updon > 0)
		return;
	updon = 0;
	if (r == U_OUT || r == U_DONE || r == U_FAIL) {
		say(upd_msg);
		fprintf(stderr, "archaic: %s\n", upd_msg);
		fflush(stderr);
	} else if (r == U_STOP && !pending)
		say("Stopped");
	else if (!pending) {
		say(ssave);	/* the status line as it was */
		pinfo = info;
	}
}

/* The picture test. Once a run, when WRP's page is here and Archaic has
 * nothing to do, it gets a test picture from WRP (a part of a sample
 * page, as wide as the frame and a quarter as high: on a slow line the
 * test takes long), in the colors in use, first in the kind that is fast
 * to decode, then in the small kind, and times the two. The status line
 * shows each one as it comes ("Picture test 1 of 2 (ABM): 3 of 7 KB"),
 * then the result: "Picture test: ABM3 is used (2.2 s, ABM 3.5 s)". The
 * small kind is used if it took 10% less. WRP's log gets the start and
 * the result. Later the pictures of the pages are timed, and the choice
 * can change (choice()): when the two took 2 times as long, one as the
 * other, the next trial comes after GAPCLEAR pictures; when they were
 * near (30%), with the next pictures (the small test picture shows less
 * of what the small kind gains on a page).
 * No second picture when the first one took less than 1/10 s (nothing to
 * win), or when its answer's header says the fast type: the same picture
 * (in colors AB8 is often smaller than the GIF).
 * A WRP with no test: Archaic starts with the fast kind, and choice()
 * does it all. A click or a key stops the test, and a scroll when the
 * frame needs a slice: it comes again later (3 times at most), with the
 * first picture's time if that came whole. Esc stops it for this run.
 * Not with -f. */
static void pictest()
{
	static Image tim;
	static char tu[MAXURL], cs[12], ta[16], tb[16];
	static char *tname[2][2] = { { "ABM", "ABM3" }, { "AB8", "GIF" } };
	static char ku[MAXURL];		/* a test whose first picture came: */
	static long kt, kn;		/*  its address, time and bytes */
	Choice *c;
	long t0, res = 20, fast = 0;
	long t[2], n[2];
	int k, m, r = -1, w, h, win, was, alike = 0, one, notest = 0, info = pinfo;

	k = ncol > 2;
	if (k && idepth != 8) {		/* colors on a black and white display: GIFs */
		ptest = 0;
		return;
	}
	c = &chs[k];
	was = c->small;
	picsize(&w, &h);
	h = h / 4 > 64 ? h / 4 : 64;	/* a quarter: see above */
	if (cval[0])
		sprintf(cs, "%.7s", cval);
	else if (wrpcol)
		sprintf(cs, "WRP's");	/* no c: WRP's own colors */
	else
		sprintf(cs, "%d", ncol);
	if (!cval[0] && wrpcol)
		sprintf(msg, "archaic-test?w=%d&h=%d", w, h);
	else
		sprintf(msg, "archaic-test?w=%d&h=%d&c=%s", w, h, cs);
	url_join(wrpu, msg, tu);
	scopy(ssave, sline, (int)sizeof ssave);
	loading = intest = ahead = 1;
	tstop = 0;
	t[0] = t[1] = n[0] = n[1] = 0;
	m = 0;
	if (kn > 0 && same(ku, tu)) {	/* the first picture came before */
		t[0] = kt;
		n[0] = kn;
		m = 1;
	}
	kn = 0;
	sprintf(pnote, "picture test starts: %s, then %s (%dx%d, %s)",
		tname[k][0], tname[k][1], w, h, cs);
	http_note = pnote;
	for (; m < 2; ++m) {
		c->small = m;
		setaccept();
		sprintf(what, "Picture test %d of 2", m + 1);
		r = -1;
		if (http_open(tu, (char *)0) < 0)
			;
		else if (http_status != 200 || !strnieq(http_type, "image/", 6))
			notest = 1;		/* an older WRP */
		else if (m && strieq(http_type, k ? "image/x-ab8" : "image/x-abm")) {
			alike = 1;		/* the fast type: the same picture */
			t[1] = t[0];
			n[1] = n[0];
			r = 0;
		} else {
			t0 = ptime(&res);
			tim.depth = idepth;
#ifdef REMOTE
			r = rslice(NSLICE, 0L, &tim);	/* the display's test slot */
#else
			r = pic_load(&tim);
#endif
			http_sync();
			if (r != 0 || stop || http_len <= 0 || http_got + 16 < http_len)
				r = -1;
			t[m] = ptime(&res) - t0;
			n[m] = http_len;
			if (http_fast > 0)
				fast = http_fast;
			if (m)			/* the fast type was the smaller one */
				alike = tim.kind == P_ABM || tim.kind == P_AB8;
			progress();
			imfree(&tim);
#ifdef REMOTE
			g_drop(NSLICE);
#endif
		}
		http_close();
		if (r != 0 || (m == 0 && t[0] < 100))
			break;
	}
	one = r == 0 && m == 0;		/* the first picture alone */
	loading = intest = ahead = 0;
	what[0] = 0;
	if (r != 0) {			/* no test, or it was stopped */
		if (m == 1 && !notest) {	/* the first picture came whole */
			scopy(ku, tu, MAXURL);
			kt = t[0];
			kn = n[0];
		}
		c->small = was;
		setaccept();
		if (notest || !stop || !(pending || tstop))
			ptest = 0;
		else
			--ptest;
		if (!pending) {
			say(stop && !notest && !tstop ? "Stopped" : ssave);
			if (!stop || notest || tstop)
				pinfo = info;	/* the line as it was */
		}
		tstop = 0;
		return;
	}
	ptest = 0;
	wrptest = 1;
	c->t[0] = t[0];
	c->r[0] = n[0];
	c->n[0] = NTRY;
	c->t[1] = one ? 0 : t[1];
	c->r[1] = one ? 0 : fast > 0 ? fast : n[0];
	c->n[1] = one ? 0 : NTRY;	/* none: no trial while pictures are fast */
	win = !one && !alike && t[0] >= 100 && lesstime(c, 1, 0, 110, 1, res);
	c->small = win;
	c->trial = 0;
	c->left = c->gap = GAP0;
	if (!one && !alike) {
		if (lesstime(c, win, !win, 200, 0, res))
			c->left = c->gap = GAPCLEAR;
		else if (!lesstime(c, win, !win, 130, 0, res))
			c->left = 1;
	}
	setaccept();
	mstext(t[win], ta);
	mstext(t[!win], tb);
	if (one)
		sprintf(msg, "Picture test: %s is used, %s (fast enough)",
			tname[k][0], ta);
	else if (alike)
		sprintf(msg, "Picture test: %s is used, %s (%s is not smaller)",
			tname[k][0], ta, k ? "the GIF" : "ABM3");
	else
		sprintf(msg, "Picture test: %s is used (%s, %s %s)", tname[k][win],
			ta, tname[k][!win], tb);
	say(msg);
	pinfo = 1;
	sprintf(pnote, "p%.200s", msg + 1);
	http_note = pnote;
	sendnote();
}

/* one step of the -s script */
static void runscript()
{
	static Event e;
	long t;
	int c;

	c = *script++ & 0377;
	e.type = E_KEY;
	e.key = c;
	if (c == '@') {
		e.type = E_DOWN;
		e.x = e.y = 0;
		e.key = 1;
		while (*script >= '0' && *script <= '9')
			e.x = e.x * 10 + *script++ - '0';
		if (*script == ',')
			++script;
		while (*script >= '0' && *script <= '9')
			e.y = e.y * 10 + *script++ - '0';
		if (*script == ';')
			++script;
	} else if (c == '~')
		e.key = '\r';
	else if (c == '%') {
		for (t = now() + 2; now() < t;)
			ui_poll();
		return;
	}
	event(&e);
	if (e.type == E_DOWN) {
		e.type = E_UP;
		event(&e);
	}
}

/* --help: all the options, short. Lines of at most 79 characters. */
static char rhelp[50];		/* -r's default, as showhelp() prints it */
static char *helpl[] = {
	"  =WxH+X+Y     window size and place (also -g WxH+X+Y)",
	"  -a           also show WRP's M, T and C menus",
	"  -c n         pictures in n colors, 2 to 256 (default: the display's or WRP's)",
	"  -f type      ask WRP for one type of pictures: gif, abm, abm3, ab8 or small",
	"               (default: Archaic times them, and asks for the faster kind)",
	"  -t           test: no window, print the page and its pictures",
	"  -v           status messages also to stderr",
	"  -o file      at the end, save the first picture (PBM or PPM)",
	"  -s script    play a script, then quit (~ Return, @x,y; click, % wait 2 s)",
	"  -r n         keys typed into the page: a new picture after n s with no",
	rhelp,
	"  -u           update Archaic now, then quit",
	"  -n           no updates",
	"  --version    print the version, then quit",
	"  --help       print this help, then quit",
	0
};

static void showhelp()
{
	int i;

	sprintf(rhelp, "               keys (default %d, 0 never)", RDEF);
	printf("Archaic v%s: a web browser for old systems, through WRP\n",
		VERSION);
	printf("usage: archaic [options] [url]\n");
	printf("  url          WRP's address (default: $WRP, else %s)\n",
		DEFURL);
	for (i = 0; helpl[i]; ++i)
		printf("%s\n", helpl[i]);
}

int main(argc, argv)
int argc;
char **argv;
{
	static Event e;
	static char *fname[] = { "gif", "abm", "abm3", "ab8", "small" };
	char *a, *url = 0, *geom = 0;
	int i, n, upd = 0;

	prog = argv[0];
	for (i = 1; i < argc; ++i) {
		a = argv[i];
		if (a[0] == '=')
			geom = a;
		else if (a[0] == '-' && a[1] && !a[2] &&
			(a[1] == 'a' || a[1] == 't' || a[1] == 'v' || a[1] == 'u' ||
			a[1] == 'n')) {
			if (a[1] == 'a')
				allset = 1;
			else if (a[1] == 't')
				headless = 1;
			else if (a[1] == 'u')
				upd = 1;
			else if (a[1] == 'n')
				updon = 0;
			else
				verbose = 1;
		} else if (a[0] == '-' && a[1] && !a[2] && i + 1 < argc &&
			(a[1] == 'o' || a[1] == 's' || a[1] == 'g' || a[1] == 'c' ||
			a[1] == 'f' || a[1] == 'r')) {
			if (a[1] == 'f') {
				a = argv[++i];
				for (fopt = F_GIF; fopt <= F_SMALL &&
					!strieq(a, fname[fopt - 1]); ++fopt)
					;
				if (fopt > F_SMALL) {
					fprintf(stderr, "archaic: -f takes gif, abm, abm3, ab8 or small\n");
					return 2;
				}
			} else if (a[1] == 'r') {
				a = argv[++i];
				rsec = atoin(a);
				if (*a < '0' || *a > '9' || rsec > 3600) {
					fprintf(stderr, "archaic: -r takes 0 to 3600 seconds\n");
					return 2;
				}
			} else if (a[1] == 'o')
				pbm = argv[++i];
			else if (a[1] == 's')
				script = argv[++i];
			else if (a[1] == 'c') {
				copt = atoin(argv[++i]);
				if (copt < 2 || copt > 256) {
					fprintf(stderr, "archaic: -c takes 2 to 256 colors\n");
					return 2;
				}
			} else
				geom = argv[++i];
		} else if (same(a, "--version")) {
#ifdef SYSID
			printf("Archaic v%s for %s\n", VERSION, SYSNAME);
#else
			printf("Archaic v%s\n", VERSION);
#endif
			return 0;
		} else if (same(a, "--help")) {
			showhelp();
			return 0;
		} else if (a[0] == '-') {
			fprintf(stderr, "usage: archaic [=WxH+X+Y] [-a] [-c colors] [-f type] [-t] [-v] [-o file] [-s script] [-r secs] [-u] [-n] [--version] [--help] [url]\n");
			return 2;
		} else
			url = a;
	}
	if (!url)
		url = getenv("WRP");
	if (!url || !url[0])
		url = DEFURL;
	/* http://host:port/ */
	u[0] = 0;
	if (!strnieq(url, "http://", 7))
		scopy(u, "http://", MAXURL);
	n = len(u);
	scopy(u + n, url, MAXURL - n);
	for (i = 7; u[i] && u[i] != '/'; ++i)
		;
	if (!u[i])
		scopy(u + i, "/", MAXURL - i);
	scopy(base, u, MAXURL);
	scopy(wrpu, u, MAXURL);
	if (upd) {		/* -u: the update alone, with no window */
		headless = 1;
		i = upd_run(wrpu, prog);
		fprintf(i == U_NONE || i == U_DONE ? stdout : stderr,
			"archaic: %s\n", upd_msg);
		return i == U_NONE || i == U_DONE ? 0 : 1;
	}
	if (headless) {
		updon = 0;	/* -t: no updates */
		winw = 640;
		winh = 400;
		fh = 13;
		fb = 10;
	} else {
		if (g_open(geom, &winw, &winh) < 0) {
			fprintf(stderr, "archaic: can't open the display\n");
			return 1;
		}
		g_font(&fh, &fb);
		g_title(wintitle());	/* Archaic: no page yet */
	}
	cw = tw("0", 1);
	bar = !headless && g_bar;
	vieww = bar ? winw - SBW : winw;
	viewh = winh - fh - 3;
	/* the colors: what the display shows (-t: none, or -c's) */
	dcolors = headless ? (copt ? (long)copt : 2L) : g_colors();
	if (dcolors < 2)
		dcolors = 2;
	/* a colormap of 256 (8 bits): 216, the web colors (WRP makes GIP's
	 * pictures for them), as the old browsers had. They are the same on
	 * every page, and x11.c takes cells only for the ones a picture
	 * uses. C has 256 too. Millions: WRP's own colors, as its -g says
	 * (216n by default, the fastest): Archaic sends no c, and C stays at
	 * WRP's line (setcol). */
	wrpcol = !copt && dcolors > 256;
	ncol = copt ? copt : dcolors >= 256 ? 216 : (int)dcolors;
	cmenu = dcolors > 2;
	idepth = cmenu ? 8 : 1;
	setaccept();
	sprintf(msg, "Archaic %s, %s", VERSION, cname(dcolors));
	say(msg);
	/* WRP's start page as the next ones: its C menu (WRP shows it
	 * for GIF), and no Up and Dn (slices) */
	for (i = 7; u[i] && u[i] != '/'; ++i)
		;
	if (!allset && u[i] == '/' && !u[i + 1] && i < MAXURL - 50) {
		if (wrpcol)
			sprintf(u + i + 1, "?m=ismap&t=gif&sl=1");
		else
			sprintf(u + i + 1, "?m=ismap&t=gif&c=%d&sl=1", ncol);
	}
	go(u, (char *)0);
	while (!quit) {
		/* keys for the page first: they came before the load */
		if (kn > 0 && !(pending && kbuf[0] == '\r')) {
			sendkeys();
			continue;
		}
		if (pending) {
			pending = 0;
			load(pendurl, pendpost ? pendbody : (char *)0);
			if (headless)
				dump();
			continue;
		}
		stop = 0;
		if (script) {
			if (!*script)
				break;
			if (!headless)
				while (g_event(&e, 0))
					event(&e);
			/* the slices a scroll needs come before the next step */
			if (!headless && slicework(1))
				continue;
			runscript();
			continue;
		}
		if (headless)
			break;
		if (resz) {		/* a new width: WRP's picture again */
			if (!rewide() && resz && g_event(&e, 2))
				event(&e);
			continue;
		}
#ifdef REMOTE
		/* on that slow line a slice takes 10 s and more: none while a
		 * part of the scroll bar is held. It comes when the button is
		 * let go, for the place where the page then is */
		if (!bpart)
#endif
		if (slicework(1))	/* the frame's slices, then the next ones */
			continue;
		if (ptest > 0 && fopt == F_AUTO && nitems > 0 && wrpform() >= 0) {
			pictest();	/* once a run, on WRP's page */
			continue;
		}
		if (updon > 0 && nitems > 0 && wrpform() >= 0) {
			autoupd();	/* once a run, on WRP's page */
			continue;
		}
		if (rdue && refresh())	/* the typed keys in a new picture */
			continue;
		/* a part of the scroll bar held down, or a new picture due:
		 * wait 1/10 s at most */
		if (g_event(&e, (bpart && bpart != B_DRAG) || rdue ? 2 : 1))
			event(&e);
		else if (bpart)
			bartick();
	}
	if (pbm)
		writepbm();
	if (!headless)
		g_close();
	return 0;
}
