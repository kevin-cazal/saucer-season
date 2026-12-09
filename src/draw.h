/*
 * draw.h - Batched, texture-free 2D renderer.
 *
 * Every primitive is turned into colored triangles appended to one vertex
 * buffer. The buffer is sent to the window by draw_flush(), which is also
 * called automatically whenever the buffer is full.
 */
#ifndef SS_DRAW_H
#define SS_DRAW_H

#include <SFML/Graphics.h>
#include <stddef.h>

#define DRAW_CAPACITY 32768

typedef struct {
    sfRenderWindow *window;
    size_t count;
    sfVertex vertices[DRAW_CAPACITY];
} draw_t;

void draw_init(draw_t *draw, sfRenderWindow *window);

/* Sends the pending triangles to the window using its current view. */
void draw_flush(draw_t *draw);

void draw_triangle(draw_t *draw, const sfVector2f points[3], sfColor color);

/* Convex quad; points are given in clockwise or counter-clockwise order. */
void draw_quad(draw_t *draw, const sfVector2f points[4], sfColor color);

/* Convex quad with one color per corner, blended across its surface. */
void draw_quad_colors(draw_t *draw, const sfVector2f points[4],
                      const sfColor colors[4]);

void draw_rect(draw_t *draw, sfFloatRect rect, sfColor color);
void draw_rect_gradient(draw_t *draw, sfFloatRect rect, sfColor top,
                        sfColor bottom);
void draw_line(draw_t *draw, sfVector2f from, sfVector2f to, float thickness,
               sfColor color);

/* Filled elliptical pie slice; angles in radians, y axis pointing down. */
void draw_sector(draw_t *draw, sfVector2f center, sfVector2f radii,
                 sfVector2f angles, sfColor color);
void draw_ellipse(draw_t *draw, sfVector2f center, sfVector2f radii,
                  sfColor color);
void draw_circle(draw_t *draw, sfVector2f center, float radius, sfColor color);

/* Ellipse turned by `angle` radians around its center. */
void draw_ellipse_rotated(draw_t *draw, sfVector2f center, sfVector2f radii,
                          float angle, sfColor color);

/* Disc that fades from `color` at its center to transparent at its edge. */
void draw_glow(draw_t *draw, sfVector2f center, float radius, sfColor color);

/* Ring arc of the given thickness; `angles` is {start, sweep} in radians. */
void draw_arc(draw_t *draw, sfVector2f center, sfVector2f radius_thickness,
              sfVector2f angles, sfColor color);

#endif /* SS_DRAW_H */
