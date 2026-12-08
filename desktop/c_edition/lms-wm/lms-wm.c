/*
 * lms-wm.c — Gestor de Ventanas Propio LMS-DE (Edicion C Puro)
 * Decoracion nativa con barra de titulo, boton cerrar [X], maximizar [+],
 * enfoque, arrastre directo desde titulo o Alt+Click, y reserva de barra superior.
 */
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/cursorfont.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>

#define TOPBAR_H 34
#define TITLE_H  24
#define BORDER_W 2
#define COL_BG       0x061021
#define COL_TITLE_A  0x0c2d57
#define COL_TITLE_I  0x111d33
#define COL_ACCENT   0x00b4ff
#define COL_CLOSE    0xd93848
#define COL_TEXT     0xf1f5f9

typedef struct Client {
	Window win;
	Window frame;
	int x, y, w, h;
	int prev_x, prev_y, prev_w, prev_h;
	int maximized;
	struct Client *next;
} Client;

static Display *dpy;
static Window root;
static int sw, sh;
static Client *clients = NULL;
static Client *drag_client = NULL;
static int drag_mode = 0;
static int drag_sx, drag_sy, orig_x, orig_y;
static GC gc;
static XFontStruct *font;

static int ignore_xerror(Display *d, XErrorEvent *e) { (void)d; (void)e; return 0; }

static Client *find_by_frame(Window f) {
	for (Client *c = clients; c; c = c->next) if (c->frame == f) return c;
	return NULL;
}

static Client *find_by_win(Window w) {
	for (Client *c = clients; c; c = c->next) if (c->win == w) return c;
	return NULL;
}

static void draw_frame(Client *c, int active) {
	if (!c) return;
	XSetForeground(dpy, gc, active ? COL_TITLE_A : COL_TITLE_I);
	XFillRectangle(dpy, c->frame, gc, 0, 0, c->w, TITLE_H);

	XSetForeground(dpy, gc, 0x1e4976);
	XFillRectangle(dpy, c->frame, gc, c->w - 48, 3, 20, TITLE_H - 6);
	XSetForeground(dpy, gc, COL_CLOSE);
	XFillRectangle(dpy, c->frame, gc, c->w - 24, 3, 20, TITLE_H - 6);

	XSetForeground(dpy, gc, COL_TEXT);
	XDrawString(dpy, c->frame, gc, c->w - 41, 16, "+", 1);
	XDrawString(dpy, c->frame, gc, c->w - 17, 16, "X", 1);

	char *name = NULL;
	if (XFetchName(dpy, c->win, &name) && name) {
		XDrawString(dpy, c->frame, gc, 8, 16, name, (int)strlen(name));
		XFree(name);
	} else {
		XDrawString(dpy, c->frame, gc, 8, 16, "LMS App", 7);
	}
	XSetWindowBorder(dpy, c->frame, active ? COL_ACCENT : 0x1e293b);
}

static void send_close(Window w) {
	Atom wm_protocols = XInternAtom(dpy, "WM_PROTOCOLS", False);
	Atom wm_delete = XInternAtom(dpy, "WM_DELETE_WINDOW", False);
	XEvent ev;
	memset(&ev, 0, sizeof(ev));
	ev.xclient.type = ClientMessage;
	ev.xclient.window = w;
	ev.xclient.message_type = wm_protocols;
	ev.xclient.format = 32;
	ev.xclient.data.l[0] = wm_delete;
	ev.xclient.data.l[1] = CurrentTime;
	XSendEvent(dpy, w, False, NoEventMask, &ev);
}

static void frame_window(Window w) {
	if (find_by_win(w)) return;
	XWindowAttributes attr;
	if (!XGetWindowAttributes(dpy, w, &attr) || attr.override_redirect) return;

	Client *c = calloc(1, sizeof(Client));
	c->win = w;
	c->w = (attr.width < 200) ? 640 : attr.width;
	c->h = (attr.height < 120) ? 400 : attr.height;
	if (c->w > sw - 20) c->w = sw - 20;
	if (c->h > sh - TOPBAR_H - TITLE_H - 20) c->h = sh - TOPBAR_H - TITLE_H - 20;
	c->x = (attr.x < 10) ? 40 : attr.x;
	c->y = (attr.y < TOPBAR_H + 6) ? TOPBAR_H + 12 : attr.y;

	c->frame = XCreateSimpleWindow(dpy, root, c->x, c->y, c->w, c->h + TITLE_H,
	    BORDER_W, COL_ACCENT, COL_BG);
	XSelectInput(dpy, c->frame, SubstructureRedirectMask | SubstructureNotifyMask |
	    ButtonPressMask | ButtonReleaseMask | PointerMotionMask | ExposureMask | EnterWindowMask);

	XAddToSaveSet(dpy, w);
	XReparentWindow(dpy, w, c->frame, 0, TITLE_H);
	XResizeWindow(dpy, w, c->w, c->h);
	XMapWindow(dpy, w);
	XMapRaised(dpy, c->frame);

	c->next = clients;
	clients = c;
	draw_frame(c, 1);
	XSetInputFocus(dpy, w, RevertToPointerRoot, CurrentTime);
}

static void unframe_window(Window w) {
	Client **pp = &clients;
	while (*pp) {
		if ((*pp)->win == w) {
			Client *c = *pp;
			*pp = c->next;
			XDestroyWindow(dpy, c->frame);
			free(c);
			return;
		}
		pp = &(*pp)->next;
	}
}

int main(void) {
	signal(SIGCHLD, SIG_IGN);
	dpy = XOpenDisplay(NULL);
	if (!dpy) return 1;

	XSetErrorHandler(ignore_xerror);
	int scr = DefaultScreen(dpy);
	root = RootWindow(dpy, scr);
	sw = DisplayWidth(dpy, scr);
	sh = DisplayHeight(dpy, scr);

	XSetWindowBackground(dpy, root, COL_BG);
	XClearWindow(dpy, root);
	XDefineCursor(dpy, root, XCreateFontCursor(dpy, XC_left_ptr));

	gc = XCreateGC(dpy, root, 0, NULL);
	font = XLoadQueryFont(dpy, "fixed");
	if (font) XSetFont(dpy, gc, font->fid);

	XSelectInput(dpy, root, SubstructureRedirectMask | SubstructureNotifyMask);

	if (fork() == 0) {
		execl("/usr/local/bin/lms-shell", "lms-shell", NULL);
		exit(0);
	}

	XEvent ev;
	while (1) {
		XNextEvent(dpy, &ev);
		if (ev.type == MapRequest) {
			frame_window(ev.xmaprequest.window);
		} else if (ev.type == UnmapNotify) {
			unframe_window(ev.xunmap.window);
		} else if (ev.type == DestroyNotify) {
			unframe_window(ev.xdestroywindow.window);
		} else if (ev.type == Expose) {
			Client *c = find_by_frame(ev.xexpose.window);
			if (c) draw_frame(c, 1);
		} else if (ev.type == EnterNotify) {
			Client *c = find_by_frame(ev.xcrossing.window);
			if (c) {
				XSetInputFocus(dpy, c->win, RevertToPointerRoot, CurrentTime);
				draw_frame(c, 1);
			}
		} else if (ev.type == ButtonPress) {
			Client *c = find_by_frame(ev.xbutton.window);
			if (c) {
				XRaiseWindow(dpy, c->frame);
				XSetInputFocus(dpy, c->win, RevertToPointerRoot, CurrentTime);
				if (ev.xbutton.y < TITLE_H) {
					if (ev.xbutton.x >= c->w - 24) {
						send_close(c->win);
					} else if (ev.xbutton.x >= c->w - 48) {
						if (!c->maximized) {
							c->prev_x = c->x; c->prev_y = c->y; c->prev_w = c->w; c->prev_h = c->h;
							c->x = 0; c->y = TOPBAR_H; c->w = sw - 4; c->h = sh - TOPBAR_H - TITLE_H - 4;
							c->maximized = 1;
						} else {
							c->x = c->prev_x; c->y = c->prev_y; c->w = c->prev_w; c->h = c->prev_h;
							c->maximized = 0;
						}
						XMoveResizeWindow(dpy, c->frame, c->x, c->y, c->w, c->h + TITLE_H);
						XResizeWindow(dpy, c->win, c->w, c->h);
						draw_frame(c, 1);
					} else {
						drag_client = c;
						drag_mode = 1;
						drag_sx = ev.xbutton.x_root; drag_sy = ev.xbutton.y_root;
						orig_x = c->x; orig_y = c->y;
					}
				}
			}
		} else if (ev.type == MotionNotify && drag_client && drag_mode == 1) {
			drag_client->x = orig_x + (ev.xmotion.x_root - drag_sx);
			drag_client->y = orig_y + (ev.xmotion.y_root - drag_sy);
			if (drag_client->y < TOPBAR_H) drag_client->y = TOPBAR_H;
			XMoveWindow(dpy, drag_client->frame, drag_client->x, drag_client->y);
		} else if (ev.type == ButtonRelease) {
			drag_client = NULL;
			drag_mode = 0;
		}
	}
	return 0;
}
