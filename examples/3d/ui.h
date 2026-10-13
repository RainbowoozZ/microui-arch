/*
** ui.h — microui overlay (camera panel, event log, status bar) + input routing.
*/

#ifndef UI_H
#define UI_H

struct App;

void ui_init(struct App *app);
void ui_build(struct App *app);    /* mu_begin + panels + detect_events + mu_end */
void ui_draw(struct App *app);     /* emit microui commands + bottom status bar */

int  ui_over_point(int x, int y);  /* is the pixel over any UI region? */
void ui_motion(struct App *app, int x, int y);
void ui_scroll(struct App *app, int dy);
void ui_mouse_down(struct App *app, int x, int y, int mu_button);
void ui_mouse_up(struct App *app, int x, int y, int mu_button);

#endif /* UI_H */