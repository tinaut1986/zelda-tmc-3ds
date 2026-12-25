#pragma once
/* WEB GUIDE (OPTIONS -> SYSTEM, off by default): the game in progress on a web page, for a PC or a
 * phone on the same network: http://<console>:8080/. Read only: nothing a browser sends changes the
 * game. docs/web-guide.md has the protocol and what it costs.
 *
 * The console does as little as possible. It sends the page (romfs:/web/index.html) and the pause
 * map's picture once, then keeps one connection open per page (server-sent events) and writes small
 * JSON messages to it: the position when it changes, the inventory when it changes. The browser draws
 * everything. The data is the snapshot the bottom screen already takes each tick
 * (port_second_screen_state.h), so the game thread does no work for it.
 *
 * Its thread runs below the game's priority, on core 1 when the app has a share of it. Every socket is
 * non-blocking: libctru sends all the socket calls of the process through one session, so a call that
 * waits would hold up the updater, the achievements and the FTP server (ftp_server_3ds.c, WaitFd). */
#include <stdbool.h>

enum { WEB_GUIDE_PORT = 8080 };

/* Main thread, once a frame: starts and stops the server as the setting says and tries again every
 * ~2 s while there is no Wi-Fi. Never waits for the thread. */
void WebGuide_Tick(void);
/* Before leaving the game: stops the server, waiting up to a second. */
void WebGuide_Shutdown(void);
/* "192.168.1.50:8080", or OFF / NO WI-FI / a short reason. Any thread. True while serving. */
bool WebGuide_Address(char* out, unsigned cap);
