/* ga_touch.h — screen control (touch) and physical control (SDL GameController)
 * for the game: directional left, A B C right, START top.
 * Buttons appear in the format of machine controller 1 (active-low bits:
 * 0x01 up, 0x02 down, 0x04 left, 0x08 right, 0x10 B, 0x20 C,
 * 0x40 A, 0x80 Start). */
#ifndef GA_TOUCH_H
#define GA_TOUCH_H
#include <SDL.h>
#include <stdint.h>

void    ga_pad_init(void);
void    ga_pad_event(const SDL_Event *e);
uint8_t ga_pad_buttons(int player);           /* 0 or 1; 0xFF = nada apertado */

/* Menu direction from the D-pad or the left stick (one per push), for any controller. */
enum { GA_NAV_NONE = 0, GA_NAV_UP, GA_NAV_DOWN, GA_NAV_LEFT, GA_NAV_RIGHT };
int     ga_pad_nav(const SDL_Event *e);
/* PC: controller event -> equivalent key of the host, or SDLK_UNKNOWN. In game: View = F1
 * (options), View+X = F9 (save states), View+Y = F6 (HD), View+Start = Esc (quit).
 * menu = 1 while a menu is open: directions, A = Enter, B/View/Start = Esc, X = S (save).
 * Call it once for every event. */
SDL_Keycode ga_pad_host_key(const SDL_Event *e, int menu);
/* draws the touch controller over the frame (on renderer, in pixels) */
void    ga_pad_draw(SDL_Renderer *r, int hd_on, int heroi);
/* Button labels follow the menu language: 0 pt, 1 en, 2 es, 3 fr (-1 = system language). */
void    ga_pad_set_lang(int lang);
int     ga_pad_take_hd_toggle(void);
/* 1 = show touch controller (Android without physical controller, or touched) */
int     ga_pad_visible(void);

#endif
