/*
 * lms-shell.c — Barra Superior y Lanzador Propio LMS-DE (Edicion C Puro)
 * Usa exclusivamente lms-term y lms-files (cero xterm/pcmanfm).
 */
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include <signal.h>

#define BAR_HEIGHT 34

typedef struct {
	const char *label;
	const char *cmd;
	int x1, x2;
} BarButton;

static BarButton buttons[] = {
	{ " [ LMS-OS ] ",   "/usr/local/bin/lms-control-panel", 8,   110 },
	{ " Terminal ",     "/usr/local/bin/lms-term",          120, 215 },
	{ " Archivos ",     "/usr/local/bin/lms-files",         225, 320 },
	{ " Navegador ",    "firefox",                          330, 435 },
	{ " Debian ABI ",   "/usr/local/bin/lms-term -e sudo /usr/local/bin/lms-debian", 445, 560 },
	{ " Instalar OS ",  "/usr/local/bin/lms-term -e sudo /usr/local/sbin/lmsbsd-install", 570, 690 },
};
#define NUM_BTNS (sizeof(buttons) / sizeof(buttons[0]))

static void launch_cmd(const char *cmd) {
	if (fork() == 0) {
		setsid();
		execl("/bin/sh", "sh", "-c", cmd, NULL);
		exit(0);
	}
}

int main(void) {
	signal(SIGCHLD, SIG_IGN);
	Display *dpy = XOpenDisplay(NULL);
	if (!dpy) return 1;

	int scr = DefaultScreen(dpy);
	Window root = RootWindow(dpy, scr);
	int sw = DisplayWidth(dpy, scr);

	XSetWindowAttributes swa;
	swa.override_redirect = True;
	swa.background_pixel = 0x0b1c38;
	swa.event_mask = ExposureMask | ButtonPressMask;

	Window bar = XCreateWindow(dpy, root, 0, 0, sw, BAR_HEIGHT, 0,
	    CopyFromParent, InputOutput, CopyFromParent,
	    CWOverrideRedirect | CWBackPixel | CWEventMask, &swa);
	XMapRaised(dpy, bar);

	GC gc = XCreateGC(dpy, bar, 0, NULL);
	XFontStruct *font = XLoadQueryFont(dpy, "fixed");
	if (font) XSetFont(dpy, gc, font->fid);

	while (1) {
		while (XPending(dpy)) {
			XEvent ev;
			XNextEvent(dpy, &ev);
			if (ev.type == ButtonPress) {
				int mx = ev.xbutton.x;
				for (size_t i = 0; i < NUM_BTNS; i++) {
					if (mx >= buttons[i].x1 && mx <= buttons[i].x2) {
						launch_cmd(buttons[i].cmd);
					}
				}
			}
		}

		XSetForeground(dpy, gc, 0x0b1c38);
		XFillRectangle(dpy, bar, gc, 0, 0, sw, BAR_HEIGHT);
		XSetForeground(dpy, gc, 0x00b4ff);
		XDrawLine(dpy, bar, gc, 0, BAR_HEIGHT - 1, sw, BAR_HEIGHT - 1);

		for (size_t i = 0; i < NUM_BTNS; i++) {
			XSetForeground(dpy, gc, (i == 0) ? 0x0284c7 : 0x16325c);
			XFillRectangle(dpy, bar, gc, buttons[i].x1, 4,
			    buttons[i].x2 - buttons[i].x1, BAR_HEIGHT - 8);
			XSetForeground(dpy, gc, 0xffffff);
			XDrawString(dpy, bar, gc, buttons[i].x1 + 8, 21,
			    buttons[i].label, (int)strlen(buttons[i].label));
		}

		time_t now = time(NULL);
		struct tm *tm_info = localtime(&now);
		char status_str[128];
		strftime(status_str, sizeof(status_str), "LMS-KERNEL: ACTIVO | Multi-ABI | %H:%M:%S", tm_info);
		int text_x = sw - 290;
		if (text_x > 700) {
			XSetForeground(dpy, gc, 0x7dd3fc);
			XDrawString(dpy, bar, gc, text_x, 21, status_str, (int)strlen(status_str));
		}
		XFlush(dpy);
		usleep(400000);
	}
	return 0;
}
