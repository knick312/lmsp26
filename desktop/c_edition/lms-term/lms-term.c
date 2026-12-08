/*
 * lms-term.c — Emulador de Terminal Propio de LMS-DE (100% C Puro + Xlib + PTY)
 * Soporta ejecucion directa de comandos via "-e <cmd>" sin xterm.
 */
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/select.h>
#include <sys/ioctl.h>
#include <signal.h>

#if defined(__FreeBSD__)
#include <libutil.h>
#else
#include <pty.h>
#endif

#define COLS 92
#define ROWS 28
#define CELL_W 7
#define CELL_H 15

static char grid[ROWS][COLS + 1];
static int cur_r = 0, cur_c = 0;

static void clear_grid(void) {
	for (int r = 0; r < ROWS; r++) {
		memset(grid[r], ' ', COLS);
		grid[r][COLS] = '\0';
	}
	cur_r = 0; cur_c = 0;
}

static void scroll_up(void) {
	for (int r = 0; r < ROWS - 1; r++) memcpy(grid[r], grid[r + 1], COLS);
	memset(grid[ROWS - 1], ' ', COLS);
	cur_r = ROWS - 1;
}

static void put_char(char ch) {
	if (ch == '\r') { cur_c = 0; return; }
	if (ch == '\n') {
		cur_c = 0;
		if (++cur_r >= ROWS) scroll_up();
		return;
	}
	if (ch == '\b' || ch == 127) {
		if (cur_c > 0) { cur_c--; grid[cur_r][cur_c] = ' '; }
		return;
	}
	if ((unsigned char)ch < 32) return;
	grid[cur_r][cur_c++] = ch;
	if (cur_c >= COLS) {
		cur_c = 0;
		if (++cur_r >= ROWS) scroll_up();
	}
}

int main(int argc, char **argv) {
	int master_fd;
	struct winsize ws = { ROWS, COLS, COLS * CELL_W, ROWS * CELL_H };
	pid_t pid = forkpty(&master_fd, NULL, NULL, &ws);
	if (pid == 0) {
		setenv("TERM", "dumb", 1);
		if (argc > 2 && strcmp(argv[1], "-e") == 0) {
			execvp(argv[2], argv + 2);
			exit(1);
		}
		const char *sh = access("/usr/local/bin/bash", X_OK) == 0 ? "/usr/local/bin/bash" : "/bin/sh";
		execl(sh, sh, "-i", NULL);
		exit(1);
	}

	fcntl(master_fd, F_SETFL, O_NONBLOCK);
	clear_grid();

	Display *dpy = XOpenDisplay(NULL);
	if (!dpy) return 1;
	int scr = DefaultScreen(dpy);
	Window win = XCreateSimpleWindow(dpy, RootWindow(dpy, scr), 80, 70,
	    COLS * CELL_W + 16, ROWS * CELL_H + 16, 1, 0x00b4ff, 0x050d1a);
	XStoreName(dpy, win, "LMS Terminal (Nativo C)");
	XSelectInput(dpy, win, ExposureMask | KeyPressMask);
	XMapWindow(dpy, win);

	GC gc = XCreateGC(dpy, win, 0, NULL);
	XFontStruct *font = XLoadQueryFont(dpy, "fixed");
	if (font) XSetFont(dpy, gc, font->fid);

	int xfd = ConnectionNumber(dpy);
	while (1) {
		fd_set fds;
		FD_ZERO(&fds);
		FD_SET(xfd, &fds);
		FD_SET(master_fd, &fds);
		int maxfd = (xfd > master_fd ? xfd : master_fd) + 1;
		select(maxfd, &fds, NULL, NULL, NULL);

		if (FD_ISSET(master_fd, &fds)) {
			char buf[512];
			ssize_t n = read(master_fd, buf, sizeof(buf));
			if (n <= 0) break;
			for (ssize_t i = 0; i < n; i++) put_char(buf[i]);
		}

		while (XPending(dpy)) {
			XEvent ev;
			XNextEvent(dpy, &ev);
			if (ev.type == KeyPress) {
				char kbuf[32];
				KeySym ks;
				int len = XLookupString(&ev.xkey, kbuf, sizeof(kbuf), &ks, NULL);
				if (ks == XK_Return) {
					write(master_fd, "\n", 1);
				} else if (ks == XK_BackSpace) {
					write(master_fd, "\b", 1);
				} else if (len > 0) {
					write(master_fd, kbuf, len);
				}
			}
		}

		XSetForeground(dpy, gc, 0x050d1a);
		XFillRectangle(dpy, win, gc, 0, 0, COLS * CELL_W + 16, ROWS * CELL_H + 16);
		XSetForeground(dpy, gc, 0xe2e8f0);
		for (int r = 0; r < ROWS; r++) {
			XDrawString(dpy, win, gc, 8, (r + 1) * CELL_H + 4, grid[r], COLS);
		}
		XSetForeground(dpy, gc, 0x00b4ff);
		XFillRectangle(dpy, win, gc, 8 + cur_c * CELL_W, cur_r * CELL_H + 6, CELL_W, CELL_H - 2);
		XFlush(dpy);
	}
	return 0;
}
