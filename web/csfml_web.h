/*
 * csfml_web.h - The subset of CSFML the game uses, for web browsers.
 *
 * The WebAssembly build compiles the very same game sources against this
 * header instead of the real CSFML: graphics go to WebGL, sounds to
 * OpenAL (Web Audio) and sockets to WebSockets. Names, types and
 * behaviour follow CSFML 2.6 so that the game cannot tell the difference.
 *
 * Limits of the browser: no listening sockets (a browser can join games
 * but not host them) and no screenshots.
 */
#ifndef SS_CSFML_WEB_H
#define SS_CSFML_WEB_H

#include <stddef.h>
#include <stdint.h>

typedef int sfBool;
#define sfFalse 0
#define sfTrue  1

typedef uint8_t sfUint8;
typedef int16_t sfInt16;
typedef uint32_t sfUint32;

/* ---- System ---------------------------------------------------------- */

typedef struct {
    float x;
    float y;
} sfVector2f;

typedef struct {
    int x;
    int y;
} sfVector2i;

typedef struct {
    unsigned x;
    unsigned y;
} sfVector2u;

typedef struct {
    int64_t microseconds;
} sfTime;

typedef struct sfClock sfClock;

extern const sfTime sfTime_Zero;

float sfTime_asSeconds(sfTime time);
sfClock *sfClock_create(void);
void sfClock_destroy(sfClock *clock);
sfTime sfClock_restart(sfClock *clock);

/* ---- Graphics and window --------------------------------------------- */

typedef struct {
    sfUint8 r;
    sfUint8 g;
    sfUint8 b;
    sfUint8 a;
} sfColor;

typedef struct {
    float left;
    float top;
    float width;
    float height;
} sfFloatRect;

typedef struct {
    sfVector2f position;
    sfColor color;
    sfVector2f texCoords;
} sfVertex;

typedef struct {
    unsigned width;
    unsigned height;
    unsigned bitsPerPixel;
} sfVideoMode;

typedef enum {
    sfTriangles = 3,
} sfPrimitiveType;

typedef enum {
    sfDefaultStyle = 7,
    sfFullscreen = 8,
} sfWindowStyle;

typedef enum {
    sfKeyUnknown = -1,
    sfKeyM,
    sfKeyP,
    sfKeyQ,
    sfKeyR,
    sfKeyEscape,
    sfKeySpace,
    sfKeyTab,
    sfKeyF11,
    sfKeyF12,
} sfKeyCode;

typedef enum {
    sfJoystickX,
    sfJoystickY,
} sfJoystickAxis;

enum { sfJoystickCount = 4 };

typedef enum {
    sfMouseLeft,
    sfMouseRight,
    sfMouseMiddle,
} sfMouseButton;

typedef enum {
    sfEvtClosed,
    sfEvtResized,
    sfEvtLostFocus,
    sfEvtTextEntered,
    sfEvtKeyPressed,
    sfEvtMouseWheelScrolled,
    sfEvtMouseButtonPressed,
    sfEvtMouseButtonReleased,
} sfEventType;

typedef struct {
    sfEventType type;
    sfKeyCode code;
} sfKeyEvent;

typedef struct {
    sfEventType type;
    sfUint32 unicode;
} sfTextEvent;

typedef struct {
    sfEventType type;
    sfMouseButton button;
} sfMouseButtonEvent;

typedef union {
    sfEventType type;
    sfKeyEvent key;
    sfTextEvent text;
    sfMouseButtonEvent mouseButton;
} sfEvent;

typedef struct sfRenderWindow sfRenderWindow;
typedef struct sfView sfView;
typedef struct sfTexture sfTexture;
typedef struct sfImage sfImage;
typedef struct sfRenderStates sfRenderStates;
typedef struct sfContextSettings sfContextSettings;

extern const sfColor sfBlack;
extern const sfColor sfWhite;
extern const sfColor sfRed;
extern const sfColor sfYellow;

sfBool sfFloatRect_contains(const sfFloatRect *rect, float x, float y);
sfVideoMode sfVideoMode_getDesktopMode(void);

sfView *sfView_createFromRect(sfFloatRect rectangle);
void sfView_destroy(sfView *view);
void sfView_setCenter(sfView *view, sfVector2f center);
void sfView_setSize(sfView *view, sfVector2f size);
void sfView_setViewport(sfView *view, sfFloatRect viewport);

sfRenderWindow *sfRenderWindow_create(sfVideoMode mode, const char *title,
                                      sfUint32 style,
                                      const sfContextSettings *settings);
void sfRenderWindow_destroy(sfRenderWindow *window);
void sfRenderWindow_close(sfRenderWindow *window);
sfBool sfRenderWindow_isOpen(const sfRenderWindow *window);
sfBool sfRenderWindow_pollEvent(sfRenderWindow *window, sfEvent *event);
sfVector2u sfRenderWindow_getSize(const sfRenderWindow *window);
void sfRenderWindow_setMouseCursorVisible(sfRenderWindow *window, sfBool show);
void sfRenderWindow_setKeyRepeatEnabled(sfRenderWindow *window, sfBool enabled);
void sfRenderWindow_setFramerateLimit(sfRenderWindow *window, unsigned limit);
void sfRenderWindow_setView(sfRenderWindow *window, const sfView *view);
sfVector2f sfRenderWindow_mapPixelToCoords(const sfRenderWindow *window,
                                           sfVector2i point,
                                           const sfView *view);
void sfRenderWindow_clear(sfRenderWindow *window, sfColor color);
void sfRenderWindow_drawPrimitives(sfRenderWindow *window,
                                   const sfVertex *vertices, size_t count,
                                   sfPrimitiveType type,
                                   const sfRenderStates *states);
void sfRenderWindow_display(sfRenderWindow *window);
sfVector2i sfMouse_getPositionRenderWindow(const sfRenderWindow *window);

/* Controllers, through the browser's Gamepad API (web_joystick.c). */
void sfJoystick_update(void);
sfBool sfJoystick_isConnected(unsigned joystick);
unsigned sfJoystick_getButtonCount(unsigned joystick);
sfBool sfJoystick_isButtonPressed(unsigned joystick, unsigned button);
float sfJoystick_getAxisPosition(unsigned joystick, sfJoystickAxis axis);

/* Screenshots are not available in a browser: creation always fails. */
sfTexture *sfTexture_create(unsigned width, unsigned height);
void sfTexture_destroy(sfTexture *texture);
void sfTexture_updateFromRenderWindow(sfTexture *texture,
                                      const sfRenderWindow *window, unsigned x,
                                      unsigned y);
sfImage *sfTexture_copyToImage(const sfTexture *texture);
sfBool sfImage_saveToFile(const sfImage *image, const char *path);
void sfImage_destroy(sfImage *image);

/* ---- Audio ----------------------------------------------------------- */

typedef struct sfSoundBuffer sfSoundBuffer;
typedef struct sfSound sfSound;

sfSoundBuffer *sfSoundBuffer_createFromSamples(const sfInt16 *samples,
                                               uint64_t count,
                                               unsigned channels,
                                               unsigned rate);
void sfSoundBuffer_destroy(sfSoundBuffer *buffer);
sfSound *sfSound_create(void);
void sfSound_destroy(sfSound *sound);
void sfSound_setBuffer(sfSound *sound, const sfSoundBuffer *buffer);
void sfSound_setLoop(sfSound *sound, sfBool loop);
void sfSound_setPitch(sfSound *sound, float pitch);
void sfSound_setVolume(sfSound *sound, float volume);
void sfSound_play(sfSound *sound);
void sfSound_stop(sfSound *sound);
void sfListener_setGlobalVolume(float volume);

/* ---- Network --------------------------------------------------------- */

#define SF_ADDRESS_LENGTH 64

typedef struct {
    char address[SF_ADDRESS_LENGTH];
} sfIpAddress;

typedef enum {
    sfSocketDone,
    sfSocketNotReady,
    sfSocketPartial,
    sfSocketDisconnected,
    sfSocketError,
} sfSocketStatus;

typedef struct sfTcpSocket sfTcpSocket;
typedef struct sfTcpListener sfTcpListener;

extern const sfIpAddress sfIpAddress_Any;

sfIpAddress sfIpAddress_fromString(const char *address);
sfUint32 sfIpAddress_toInteger(sfIpAddress address);

sfTcpSocket *sfTcpSocket_create(void);
void sfTcpSocket_destroy(sfTcpSocket *socket);
void sfTcpSocket_setBlocking(sfTcpSocket *socket, sfBool blocking);
sfSocketStatus sfTcpSocket_connect(sfTcpSocket *socket, sfIpAddress host,
                                   unsigned short port, sfTime timeout);
void sfTcpSocket_disconnect(sfTcpSocket *socket);
unsigned short sfTcpSocket_getRemotePort(const sfTcpSocket *socket);
sfSocketStatus sfTcpSocket_sendPartial(sfTcpSocket *socket, const void *data,
                                       size_t size, size_t *sent);
sfSocketStatus sfTcpSocket_receive(sfTcpSocket *socket, void *data, size_t size,
                                   size_t *received);

/* Browsers cannot listen: sfTcpListener_listen() always fails. */
sfTcpListener *sfTcpListener_create(void);
void sfTcpListener_destroy(sfTcpListener *listener);
void sfTcpListener_setBlocking(sfTcpListener *listener, sfBool blocking);
sfSocketStatus sfTcpListener_listen(sfTcpListener *listener,
                                    unsigned short port, sfIpAddress address);
sfSocketStatus sfTcpListener_accept(sfTcpListener *listener,
                                    sfTcpSocket **connected);

#endif /* SS_CSFML_WEB_H */
