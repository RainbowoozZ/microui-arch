/*
** renderer.h — SDL window + OpenGL 2D overlay renderer (quad batching).
** IO module: depends on SDL2 + GL + microui's atlas (atlas.inl).
*/

#ifndef RENDERER_H
#define RENDERER_H

#include "microui.h"

int  renderer_init(const char *title, int w, int h);   /* 0 ok, -1 fail */
void renderer_resize(int w, int h);
void renderer_present(void);      /* swap the front/back buffers */
void renderer_shutdown(void);
int  renderer_width(void);
int  renderer_height(void);

/* 2D draw calls (batched; drawn on next r_flush / renderer flush) */
void r_draw_rect(mu_Rect rect, mu_Color color);
void r_draw_text(const char *text, mu_Vec2 pos, mu_Color color);
void r_draw_icon(int id, mu_Rect rect, mu_Color color);
void r_set_clip_rect(mu_Rect rect);   /* flushes, then set glScissor */
void r_flush(void);
int  r_text_width(const char *text, int len);
int  r_text_height(void);

#endif /* RENDERER_H */