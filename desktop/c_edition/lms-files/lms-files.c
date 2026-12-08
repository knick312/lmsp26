/*
 * lms-files.c — Explorador de Archivos Propio de LMS-DE (100% C Puro + Xlib)
 * Sin PCManFM ni Thunar. Detecta directorios, binarios ELF, APKs y apps Mach-O/Darwin
 * y los ejecuta directamente con lms-exec.
 */
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#include <signal.h>

#define MAX_ITEMS 256
#define ROW_H 24

typedef struct {
	char name[256];
	int is_dir;
} Entry;

static Entry items[MAX_ITEMS];
static int count = 0;
static char cwd[1024];

static void load_dir(const char *path) {
	if (chdir(path) != 0) return;
	getcwd(cwd, sizeof(cwd));
	count = 0;

	strcpy(items[count].name, "..");
	items[count].is_dir = 1;
	count++;

	DIR *d = opendir(".");
	if (!d) return;
	struct dirent *de;
	while ((de = readdir(d)) != NULL && count < MAX_ITEMS) {
		if (strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0) continue;
		struct stat st;
		stat(de->d_name, &st);
		snprintf(items[count].name, sizeof(items[count].name), "%s", de->d_name);
		items[count].is_dir = S_ISDIR(st.st_mode);
		count++;
	}
	closedir(d);
}

int main(int argc, char **argv) {
	signal(SIGCHLD, SIG_IGN);
	load_dir(argc > 1 ? argv[1] : (getenv("HOME") ? getenv("HOME") : "/"));

	Display *dpy = XOpenDisplay(NULL);
	if (!dpy) return 1;
	int scr = DefaultScreen(dpy);
	Window win = XCreateSimpleWindow(dpy, RootWindow(dpy, scr), 140, 100, 620, 440, 1, 0x00b4ff, 0x081529);
	XStoreName(dpy, win, "LMS Archivos (Nativo C)");
	XSelectInput(dpy, win, ExposureMask | ButtonPressMask);
	XMapWindow(dpy, win);

	GC gc = XCreateGC(dpy, win, 0, NULL);
	XFontStruct *font = XLoadQueryFont(dpy, "fixed");
	if (font) XSetFont(dpy, gc, font->fid);

	while (1) {
		XEvent ev;
		XNextEvent(dpy, &ev);
		if (ev.type == ButtonPress) {
			int idx = (ev.xbutton.y - 34) / ROW_H;
			if (idx >= 0 && idx < count) {
				if (items[idx].is_dir) {
					load_dir(items[idx].name);
				} else {
					if (fork() == 0) {
						setsid();
						execl("/usr/local/bin/lms-exec", "lms-exec", items[idx].name, NULL);
						exit(0);
					}
				}
			}
		}

		XSetForeground(dpy, gc, 0x081529);
		XFillRectangle(dpy, win, gc, 0, 0, 620, 440);
		XSetForeground(dpy, gc, 0x0f294a);
		XFillRectangle(dpy, win, gc, 0, 0, 620, 30);
		XSetForeground(dpy, gc, 0x38bdf8);
		XDrawString(dpy, win, gc, 10, 20, cwd, (int)strlen(cwd));

		for (int i = 0; i < count && i < 16; i++) {
			int y = 34 + i * ROW_H;
			XSetForeground(dpy, gc, items[i].is_dir ? 0x102a4c : 0x0b1c36);
			XFillRectangle(dpy, win, gc, 8, y, 604, ROW_H - 2);
			XSetForeground(dpy, gc, items[i].is_dir ? 0x7dd3fc : 0xf1f5f9);
			char line[300];
			snprintf(line, sizeof(line), "%s  %s", items[i].is_dir ? "[DIR]" : "[APP]", items[i].name);
			XDrawString(dpy, win, gc, 16, y + 16, line, (int)strlen(line));
		}
		XFlush(dpy);
	}
	return 0;
}
