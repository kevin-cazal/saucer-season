/*
 * draw.c - Batched, texture-free 2D renderer.
 */
#include "draw.h"

#include "config.h"
#include "util.h"

#include <math.h>

#define SEGMENTS_MIN        6
#define SEGMENTS_MAX        64
#define SEGMENTS_PER_RADIUS 0.5f

static void reserve(draw_t *draw, size_t vertex_count)
{
    if (draw->count + vertex_count > DRAW_CAPACITY) {
        draw_flush(draw);
    }
}

static void push(draw_t *draw, sfVector2f position, sfColor color)
{
    sfVertex *vertex = &draw->vertices[draw->count];

    vertex->position = position;
    vertex->color = color;
    vertex->texCoords = vec2(0.0f, 0.0f);
    draw->count++;
}

/* Number of segments needed for a smooth arc of that size and sweep. */
static int segment_count(float radius, float sweep)
{
    float full = (float)SEGMENTS_MIN + radius * SEGMENTS_PER_RADIUS;
    float partial = full * fabsf(sweep) / TAU_F;

    return (int)math_clamp(partial, (float)SEGMENTS_MIN, (float)SEGMENTS_MAX);
}

static sfVector2f ellipse_point(sfVector2f center, sfVector2f radii,
                                float angle)
{
    return vec2(center.x + cosf(angle) * radii.x,
                center.y + sinf(angle) * radii.y);
}

void draw_init(draw_t *draw, sfRenderWindow *window)
{
    draw->window = window;
    draw->count = 0;
}

void draw_flush(draw_t *draw)
{
    if (draw->count == 0) {
        return;
    }
    sfRenderWindow_drawPrimitives(draw->window, draw->vertices, draw->count,
                                  sfTriangles, NULL);
    draw->count = 0;
}

void draw_triangle(draw_t *draw, const sfVector2f points[3], sfColor color)
{
    reserve(draw, 3);
    push(draw, points[0], color);
    push(draw, points[1], color);
    push(draw, points[2], color);
}

void draw_quad(draw_t *draw, const sfVector2f points[4], sfColor color)
{
    reserve(draw, 6);
    push(draw, points[0], color);
    push(draw, points[1], color);
    push(draw, points[2], color);
    push(draw, points[0], color);
    push(draw, points[2], color);
    push(draw, points[3], color);
}

void draw_quad_colors(draw_t *draw, const sfVector2f points[4],
                      const sfColor colors[4])
{
    reserve(draw, 6);
    push(draw, points[0], colors[0]);
    push(draw, points[1], colors[1]);
    push(draw, points[2], colors[2]);
    push(draw, points[0], colors[0]);
    push(draw, points[2], colors[2]);
    push(draw, points[3], colors[3]);
}

void draw_rect(draw_t *draw, sfFloatRect rect, sfColor color)
{
    draw_rect_gradient(draw, rect, color, color);
}

void draw_rect_gradient(draw_t *draw, sfFloatRect rect, sfColor top,
                        sfColor bottom)
{
    float right = rect.left + rect.width;
    float low = rect.top + rect.height;

    reserve(draw, 6);
    push(draw, vec2(rect.left, rect.top), top);
    push(draw, vec2(right, rect.top), top);
    push(draw, vec2(right, low), bottom);
    push(draw, vec2(rect.left, rect.top), top);
    push(draw, vec2(right, low), bottom);
    push(draw, vec2(rect.left, low), bottom);
}

void draw_line(draw_t *draw, sfVector2f from, sfVector2f to, float thickness,
               sfColor color)
{
    float dx = to.x - from.x;
    float dy = to.y - from.y;
    float length = sqrtf(dx * dx + dy * dy);
    sfVector2f normal;
    sfVector2f points[4];

    if (length <= 0.0f) {
        return;
    }
    normal =
        vec2(-dy / length * thickness * 0.5f, dx / length * thickness * 0.5f);
    points[0] = vec2(from.x + normal.x, from.y + normal.y);
    points[1] = vec2(to.x + normal.x, to.y + normal.y);
    points[2] = vec2(to.x - normal.x, to.y - normal.y);
    points[3] = vec2(from.x - normal.x, from.y - normal.y);
    draw_quad(draw, points, color);
}

void draw_sector(draw_t *draw, sfVector2f center, sfVector2f radii,
                 sfVector2f angles, sfColor color)
{
    float larger = (radii.x > radii.y) ? radii.x : radii.y;
    int segments = segment_count(larger, angles.y);
    float step = angles.y / (float)segments;

    reserve(draw, (size_t)segments * 3);
    for (int i = 0; i < segments; i++) {
        float angle = angles.x + step * (float)i;

        push(draw, center, color);
        push(draw, ellipse_point(center, radii, angle), color);
        push(draw, ellipse_point(center, radii, angle + step), color);
    }
}

void draw_ellipse(draw_t *draw, sfVector2f center, sfVector2f radii,
                  sfColor color)
{
    draw_sector(draw, center, radii, vec2(0.0f, TAU_F), color);
}

void draw_circle(draw_t *draw, sfVector2f center, float radius, sfColor color)
{
    draw_ellipse(draw, center, vec2(radius, radius), color);
}

static sfVector2f rotated_point(sfVector2f center, sfVector2f radii,
                                float angle, float turn)
{
    float x = cosf(angle) * radii.x;
    float y = sinf(angle) * radii.y;

    return vec2(center.x + x * cosf(turn) - y * sinf(turn),
                center.y + x * sinf(turn) + y * cosf(turn));
}

void draw_ellipse_rotated(draw_t *draw, sfVector2f center, sfVector2f radii,
                          float angle, sfColor color)
{
    float larger = (radii.x > radii.y) ? radii.x : radii.y;
    int segments = segment_count(larger, TAU_F);
    float step = TAU_F / (float)segments;

    reserve(draw, (size_t)segments * 3);
    for (int i = 0; i < segments; i++) {
        float from = step * (float)i;

        push(draw, center, color);
        push(draw, rotated_point(center, radii, from, angle), color);
        push(draw, rotated_point(center, radii, from + step, angle), color);
    }
}

void draw_glow(draw_t *draw, sfVector2f center, float radius, sfColor color)
{
    int segments = segment_count(radius, TAU_F);
    float step = TAU_F / (float)segments;
    sfVector2f radii = vec2(radius, radius);
    sfColor edge = color_fade(color, 0.0f);

    reserve(draw, (size_t)segments * 3);
    for (int i = 0; i < segments; i++) {
        float angle = step * (float)i;

        push(draw, center, color);
        push(draw, ellipse_point(center, radii, angle), edge);
        push(draw, ellipse_point(center, radii, angle + step), edge);
    }
}

void draw_arc(draw_t *draw, sfVector2f center, sfVector2f radius_thickness,
              sfVector2f angles, sfColor color)
{
    float outer = radius_thickness.x + radius_thickness.y * 0.5f;
    float inner = radius_thickness.x - radius_thickness.y * 0.5f;
    int segments = segment_count(outer, angles.y);
    float step = angles.y / (float)segments;

    for (int i = 0; i < segments; i++) {
        float angle = angles.x + step * (float)i;
        sfVector2f points[4];

        points[0] = ellipse_point(center, vec2(outer, outer), angle);
        points[1] = ellipse_point(center, vec2(outer, outer), angle + step);
        points[2] = ellipse_point(center, vec2(inner, inner), angle + step);
        points[3] = ellipse_point(center, vec2(inner, inner), angle);
        draw_quad(draw, points, color);
    }
}
