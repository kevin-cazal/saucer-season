/*
 * web_window.c - Browser port of CSFML: clock, window, events, WebGL.
 */
#include "csfml_web.h"

#include <GLES2/gl2.h>
#include <emscripten/emscripten.h>
#include <emscripten/html5.h>
#include <stdlib.h>
#include <string.h>

#define CANVAS          "#canvas"
#define EVENT_CAPACITY  64
#define BACKSPACE       8u
#define SAVE_SYNC_EVERY 300 /* Frames between two flushes of the save. */
#define SAVE_SYNC_SCRIPT                                                       \
    "if (Module['saveReady']) FS.syncfs(false, function (e) {});"

struct sfClock {
    double started; /* Milliseconds. */
};

struct sfView {
    sfVector2f center;
    sfVector2f size;
    sfFloatRect viewport; /* Fractions of the window. */
};

struct sfRenderWindow {
    EMSCRIPTEN_WEBGL_CONTEXT_HANDLE context;
    GLuint program;
    GLuint buffer;
    GLint view_uniform;
    sfView view;
    sfVector2u size; /* Canvas size, in device pixels. */
    sfVector2i mouse;
    sfEvent events[EVENT_CAPACITY];
    int event_first;
    int event_count;
    int frames;
    sfBool open;
};

typedef struct {
    const char *code; /* KeyboardEvent.code */
    sfKeyCode key;
} key_name_t;

static const key_name_t KEY_NAMES[] = {
    {"KeyM", sfKeyM},  {"KeyP", sfKeyP},        {"KeyQ", sfKeyQ},
    {"KeyR", sfKeyR},  {"Escape", sfKeyEscape}, {"Space", sfKeySpace},
    {"Tab", sfKeyTab}, {"F11", sfKeyF11},       {"F12", sfKeyF12},
};

static const char VERTEX_SHADER[] =
    "attribute vec2 position;\n"
    "attribute vec4 color;\n"
    "uniform vec4 view;\n" /* center.xy, half size.xy */
    "varying vec4 tint;\n"
    "void main() {\n"
    "    vec2 p = (position - view.xy) / view.zw;\n"
    "    gl_Position = vec4(p.x, -p.y, 0.0, 1.0);\n"
    "    tint = color;\n"
    "}\n";

static const char FRAGMENT_SHADER[] = "precision mediump float;\n"
                                      "varying vec4 tint;\n"
                                      "void main() { gl_FragColor = tint; }\n";

const sfTime sfTime_Zero = {0};
const sfColor sfBlack = {0, 0, 0, 255};
const sfColor sfWhite = {255, 255, 255, 255};
const sfColor sfRed = {255, 0, 0, 255};
const sfColor sfYellow = {255, 255, 0, 255};

float sfTime_asSeconds(sfTime time)
{
    return (float)((double)time.microseconds / 1e6);
}

sfClock *sfClock_create(void)
{
    sfClock *clock = calloc(1, sizeof(*clock));

    if (clock != NULL) {
        clock->started = emscripten_get_now();
    }
    return clock;
}

void sfClock_destroy(sfClock *clock)
{
    free(clock);
}

sfTime sfClock_restart(sfClock *clock)
{
    double now = emscripten_get_now();
    sfTime elapsed = {(int64_t)((now - clock->started) * 1000.0)};

    clock->started = now;
    return elapsed;
}

sfBool sfFloatRect_contains(const sfFloatRect *rect, float x, float y)
{
    return x >= rect->left && x < rect->left + rect->width && y >= rect->top &&
           y < rect->top + rect->height;
}

sfVideoMode sfVideoMode_getDesktopMode(void)
{
    sfVideoMode mode = {1280, 720, 32};

    return mode; /* The canvas follows the page: see fit_canvas(). */
}

sfView *sfView_createFromRect(sfFloatRect rectangle)
{
    sfView *view = calloc(1, sizeof(*view));

    if (view != NULL) {
        view->center.x = rectangle.left + rectangle.width * 0.5f;
        view->center.y = rectangle.top + rectangle.height * 0.5f;
        view->size.x = rectangle.width;
        view->size.y = rectangle.height;
        view->viewport = (sfFloatRect){0.0f, 0.0f, 1.0f, 1.0f};
    }
    return view;
}

void sfView_destroy(sfView *view)
{
    free(view);
}

void sfView_setCenter(sfView *view, sfVector2f center)
{
    view->center = center;
}

void sfView_setSize(sfView *view, sfVector2f size)
{
    view->size = size;
}

void sfView_setViewport(sfView *view, sfFloatRect viewport)
{
    view->viewport = viewport;
}

static void push_event(sfRenderWindow *window, sfEvent event)
{
    int slot = (window->event_first + window->event_count) % EVENT_CAPACITY;

    if (window->event_count < EVENT_CAPACITY) {
        window->events[slot] = event;
        window->event_count++;
    }
}

/* Gives the canvas one device pixel per screen pixel of its CSS box. */
static void fit_canvas(sfRenderWindow *window)
{
    double width = 0.0;
    double height = 0.0;
    double ratio = emscripten_get_device_pixel_ratio();

    emscripten_get_element_css_size(CANVAS, &width, &height);
    window->size.x = (unsigned)(width * ratio);
    window->size.y = (unsigned)(height * ratio);
    emscripten_set_canvas_element_size(CANVAS, (int)window->size.x,
                                       (int)window->size.y);
}

/* Mouse position in device pixels, like the canvas. */
static void track_mouse(sfRenderWindow *window, const EmscriptenMouseEvent *e)
{
    double ratio = emscripten_get_device_pixel_ratio();

    window->mouse.x = (int)((double)e->targetX * ratio);
    window->mouse.y = (int)((double)e->targetY * ratio);
}

static EM_BOOL on_mouse(int type, const EmscriptenMouseEvent *e, void *user)
{
    static const sfMouseButton BUTTONS[] = {sfMouseLeft, sfMouseMiddle,
                                            sfMouseRight};
    sfRenderWindow *window = user;
    sfEvent event;

    track_mouse(window, e);
    if (type == EMSCRIPTEN_EVENT_MOUSEMOVE || e->button > 2) {
        return EM_TRUE;
    }
    event.mouseButton.type = (type == EMSCRIPTEN_EVENT_MOUSEDOWN)
                                 ? sfEvtMouseButtonPressed
                                 : sfEvtMouseButtonReleased;
    event.mouseButton.button = BUTTONS[e->button];
    push_event(window, event);
    return EM_TRUE;
}

static EM_BOOL on_wheel(int type, const EmscriptenWheelEvent *e, void *user)
{
    sfEvent event;

    (void)type;
    (void)e;
    event.type = sfEvtMouseWheelScrolled;
    push_event(user, event);
    return EM_TRUE;
}

/* Typed characters reach the game as text, like sfEvtTextEntered. */
static void push_text(sfRenderWindow *window, const EmscriptenKeyboardEvent *e)
{
    sfEvent event;

    event.text.type = sfEvtTextEntered;
    if (strcmp(e->key, "Backspace") == 0) {
        event.text.unicode = BACKSPACE;
    } else if (e->key[0] >= ' ' && e->key[0] < 127 && e->key[1] == '\0') {
        event.text.unicode = (sfUint32)e->key[0];
    } else {
        return;
    }
    push_event(window, event);
}

static EM_BOOL on_key(int type, const EmscriptenKeyboardEvent *e, void *user)
{
    sfRenderWindow *window = user;
    sfEvent event;

    (void)type;
    if (e->ctrlKey || e->metaKey || e->altKey) {
        return EM_FALSE; /* Browser shortcuts stay with the browser. */
    }
    push_text(window, e);
    if (e->repeat) {
        return EM_TRUE; /* Key repeat is disabled, as on the desktop. */
    }
    event.key.type = sfEvtKeyPressed;
    event.key.code = sfKeyUnknown;
    for (size_t i = 0; i < sizeof(KEY_NAMES) / sizeof(KEY_NAMES[0]); i++) {
        if (strcmp(e->code, KEY_NAMES[i].code) == 0) {
            event.key.code = KEY_NAMES[i].key;
        }
    }
    push_event(window, event);
    return event.key.code != sfKeyF12; /* F12 opens the browser's tools. */
}

static EM_BOOL on_resize(int type, const EmscriptenUiEvent *e, void *user)
{
    sfEvent event;

    (void)type;
    (void)e;
    fit_canvas(user);
    event.type = sfEvtResized;
    push_event(user, event);
    return EM_TRUE;
}

static EM_BOOL on_blur(int type, const EmscriptenFocusEvent *e, void *user)
{
    sfEvent event;

    (void)type;
    (void)e;
    event.type = sfEvtLostFocus;
    push_event(user, event);
    return EM_TRUE;
}

/* Registers (or, with `window` NULL and no handlers, removes) callbacks. */
static void listen(sfRenderWindow *window, sfBool enabled)
{
    const char *page = EMSCRIPTEN_EVENT_TARGET_WINDOW;

    emscripten_set_mousedown_callback(CANVAS, window, EM_TRUE,
                                      enabled ? on_mouse : NULL);
    emscripten_set_mouseup_callback(CANVAS, window, EM_TRUE,
                                    enabled ? on_mouse : NULL);
    emscripten_set_mousemove_callback(CANVAS, window, EM_TRUE,
                                      enabled ? on_mouse : NULL);
    emscripten_set_wheel_callback(CANVAS, window, EM_TRUE,
                                  enabled ? on_wheel : NULL);
    emscripten_set_keydown_callback(page, window, EM_TRUE,
                                    enabled ? on_key : NULL);
    emscripten_set_resize_callback(page, window, EM_TRUE,
                                   enabled ? on_resize : NULL);
    emscripten_set_blur_callback(page, window, EM_TRUE,
                                 enabled ? on_blur : NULL);
}

static GLuint compile(GLenum type, const char *source)
{
    GLuint shader = glCreateShader(type);

    glShaderSource(shader, 1, &source, NULL);
    glCompileShader(shader);
    return shader;
}

/* Builds the single shader used for every triangle; false on failure. */
static sfBool create_pipeline(sfRenderWindow *window)
{
    GLuint vertex = compile(GL_VERTEX_SHADER, VERTEX_SHADER);
    GLuint fragment = compile(GL_FRAGMENT_SHADER, FRAGMENT_SHADER);
    GLint linked = GL_FALSE;

    window->program = glCreateProgram();
    glAttachShader(window->program, vertex);
    glAttachShader(window->program, fragment);
    glBindAttribLocation(window->program, 0, "position");
    glBindAttribLocation(window->program, 1, "color");
    glLinkProgram(window->program);
    glDeleteShader(vertex);
    glDeleteShader(fragment);
    glGetProgramiv(window->program, GL_LINK_STATUS, &linked);
    if (linked != GL_TRUE) {
        return sfFalse;
    }
    glUseProgram(window->program);
    window->view_uniform = glGetUniformLocation(window->program, "view");
    glGenBuffers(1, &window->buffer);
    glBindBuffer(GL_ARRAY_BUFFER, window->buffer);
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(sfVertex),
                          (const void *)offsetof(sfVertex, position));
    glVertexAttribPointer(1, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(sfVertex),
                          (const void *)offsetof(sfVertex, color));
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    return sfTrue;
}

sfRenderWindow *sfRenderWindow_create(sfVideoMode mode, const char *title,
                                      sfUint32 style,
                                      const sfContextSettings *settings)
{
    sfRenderWindow *window = calloc(1, sizeof(*window));
    EmscriptenWebGLContextAttributes attributes;

    (void)mode;
    (void)settings;
    if (window == NULL) {
        return NULL;
    }
    emscripten_webgl_init_context_attributes(&attributes);
    attributes.alpha = EM_FALSE;
    attributes.depth = EM_FALSE;
    attributes.antialias = EM_TRUE;
    window->context = emscripten_webgl_create_context(CANVAS, &attributes);
    if (window->context <= 0 ||
        emscripten_webgl_make_context_current(window->context) !=
            EMSCRIPTEN_RESULT_SUCCESS ||
        !create_pipeline(window)) {
        sfRenderWindow_destroy(window);
        return NULL;
    }
    emscripten_set_window_title(title);
    if (style == sfFullscreen) {
        emscripten_request_fullscreen(CANVAS, EM_FALSE);
    } else {
        emscripten_exit_fullscreen();
    }
    fit_canvas(window);
    listen(window, sfTrue);
    window->view.viewport = (sfFloatRect){0.0f, 0.0f, 1.0f, 1.0f};
    window->open = sfTrue;
    return window;
}

void sfRenderWindow_destroy(sfRenderWindow *window)
{
    if (window == NULL) {
        return;
    }
    listen(NULL, sfFalse);
    if (window->context > 0) {
        emscripten_webgl_destroy_context(window->context);
    }
    free(window);
}

void sfRenderWindow_close(sfRenderWindow *window)
{
    window->open = sfFalse;
}

sfBool sfRenderWindow_isOpen(const sfRenderWindow *window)
{
    return window->open;
}

sfBool sfRenderWindow_pollEvent(sfRenderWindow *window, sfEvent *event)
{
    if (window->event_count == 0) {
        return sfFalse;
    }
    *event = window->events[window->event_first];
    window->event_first = (window->event_first + 1) % EVENT_CAPACITY;
    window->event_count--;
    return sfTrue;
}

sfVector2u sfRenderWindow_getSize(const sfRenderWindow *window)
{
    return window->size;
}

void sfRenderWindow_setMouseCursorVisible(sfRenderWindow *window, sfBool show)
{
    (void)window;
    emscripten_run_script(show ? "Module['canvas'].style.cursor = 'default';"
                               : "Module['canvas'].style.cursor = 'none';");
}

void sfRenderWindow_setKeyRepeatEnabled(sfRenderWindow *window, sfBool enabled)
{
    (void)window;
    (void)enabled; /* Repeated keys are always dropped: see on_key(). */
}

void sfRenderWindow_setFramerateLimit(sfRenderWindow *window, unsigned limit)
{
    (void)window;
    (void)limit; /* The browser paces the frames. */
}

void sfRenderWindow_setView(sfRenderWindow *window, const sfView *view)
{
    window->view = *view;
}

/* The part of the canvas a view draws into, in device pixels. */
static sfFloatRect view_pixels(const sfRenderWindow *window, const sfView *view)
{
    sfFloatRect pixels = {view->viewport.left * (float)window->size.x,
                          view->viewport.top * (float)window->size.y,
                          view->viewport.width * (float)window->size.x,
                          view->viewport.height * (float)window->size.y};

    return pixels;
}

sfVector2f sfRenderWindow_mapPixelToCoords(const sfRenderWindow *window,
                                           sfVector2i point, const sfView *view)
{
    sfFloatRect pixels = view_pixels(window, view);
    sfVector2f coords = view->center;

    if (pixels.width > 0.0f && pixels.height > 0.0f) {
        coords.x += (((float)point.x - pixels.left) / pixels.width - 0.5f) *
                    view->size.x;
        coords.y += (((float)point.y - pixels.top) / pixels.height - 0.5f) *
                    view->size.y;
    }
    return coords;
}

void sfRenderWindow_clear(sfRenderWindow *window, sfColor color)
{
    glViewport(0, 0, (GLsizei)window->size.x, (GLsizei)window->size.y);
    glClearColor((float)color.r / 255.0f, (float)color.g / 255.0f,
                 (float)color.b / 255.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
}

void sfRenderWindow_drawPrimitives(sfRenderWindow *window,
                                   const sfVertex *vertices, size_t count,
                                   sfPrimitiveType type,
                                   const sfRenderStates *states)
{
    sfFloatRect pixels = view_pixels(window, &window->view);

    (void)type; /* The game only draws triangles. */
    (void)states;
    /* OpenGL counts rows from the bottom of the canvas. */
    glViewport((GLint)pixels.left,
               (GLint)((float)window->size.y - pixels.top - pixels.height),
               (GLsizei)pixels.width, (GLsizei)pixels.height);
    glUniform4f(window->view_uniform, window->view.center.x,
                window->view.center.y, window->view.size.x * 0.5f,
                window->view.size.y * 0.5f);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(count * sizeof(*vertices)),
                 vertices, GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)count);
}

void sfRenderWindow_display(sfRenderWindow *window)
{
    /* The browser shows the frame; use the pause to persist the save. */
    if (++window->frames % SAVE_SYNC_EVERY == 0) {
        emscripten_run_script(SAVE_SYNC_SCRIPT);
    }
}

sfVector2i sfMouse_getPositionRenderWindow(const sfRenderWindow *window)
{
    return window->mouse;
}

sfTexture *sfTexture_create(unsigned width, unsigned height)
{
    (void)width;
    (void)height;
    return NULL;
}

void sfTexture_destroy(sfTexture *texture)
{
    (void)texture;
}

void sfTexture_updateFromRenderWindow(sfTexture *texture,
                                      const sfRenderWindow *window, unsigned x,
                                      unsigned y)
{
    (void)texture;
    (void)window;
    (void)x;
    (void)y;
}

sfImage *sfTexture_copyToImage(const sfTexture *texture)
{
    (void)texture;
    return NULL;
}

sfBool sfImage_saveToFile(const sfImage *image, const char *path)
{
    (void)image;
    (void)path;
    return sfFalse;
}

void sfImage_destroy(sfImage *image)
{
    (void)image;
}
