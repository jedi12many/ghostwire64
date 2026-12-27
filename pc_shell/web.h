/*
 * What the browser version does its own way. Its files are only in memory, so
 * each save is copied to the browser's own storage, which stays on the
 * player's computer, and is brought back before the game starts.
 */
#ifndef WEB_H
#define WEB_H

void web_fetch(const char *path);       /* storage to file, if it is there */
int web_keep(const char *path);         /* file to storage, 1 on success   */
/* The most whole screen pixels to one of a picture w by h, 1 to most. */
int web_zoom(int w, int h, int most);
int web_hidden(void);                   /* is the page out of sight?      */
void web_fit(int w, int h);             /* show w by h of those pixels     */
void web_ready(const char *build);      /* show the game, and which it is  */

#endif
