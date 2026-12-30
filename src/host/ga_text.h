/* ga_text.h — text drawn over the game (F1 options, F9 save states, notices), in the
 * languages of the title menu: 0 Portuguese, 1 English, 2 Spanish, 3 French.
 *
 * Plain ASCII only: the 8x8 font (ga_font.h) has no accents. Limits, in characters:
 * item names 16, item values 14, full lines 33. */
#ifndef GA_TEXT_H
#define GA_TEXT_H

#include <stdio.h>
#include "../core/ga_smoke.h"

typedef struct GaText {
    const char *title, *item[8], *yes, *no, *custom, *behind, *front, *opt_help;
    const char *off, *all, *dust, *fog, *magic, *smoke;
    const char *hd_bg, *hd_tex;
    const char *save_title, *used, *empty, *save_help1, *save_help2;
} GaText;

static const GaText GA_TEXTS[4] = {
    {"RESOLUCAO E ESCALA",
     {"ESCALA DA JANELA", "TELA CHEIA", "ASPECTO", "ESCALA INTEIRA", "FUMACA (F5)",
      "FORCA DA FUMACA", "CAMADA NEBLINA", "APLICAR E FECHAR"},
     "SIM", "NAO", "PERS.", "ATRAS", "FRENTE", "SETAS: MUDAR  F1/ESC: FECHAR",
     "DESLIGADO", "TUDO", "POEIRA", "NEBLINA", "MAGIA", "FUMACA",
     "FUNDO HD", "TEXTURAS HD",
     "SALVAR ESTADO", "OCUPADO", "VAZIO",
     "ENTER/A CARREGAR   S/X SALVAR", "CIMA/BAIXO SLOT  F9/ESC/B FECHAR"},
    {"RESOLUTION AND SCALE",
     {"WINDOW SCALE", "FULLSCREEN", "ASPECT RATIO", "INTEGER SCALE", "SMOKE (F5)",
      "SMOKE STRENGTH", "FOG LAYER", "APPLY AND CLOSE"},
     "YES", "NO", "CUSTOM", "BEHIND", "FRONT", "ARROWS: CHANGE  F1/ESC: CLOSE",
     "OFF", "ALL", "DUST", "FOG", "MAGIC", "SMOKE",
     "HD BACKGROUND", "HD TEXTURES",
     "SAVE STATES", "USED", "EMPTY",
     "ENTER/A LOAD   S/X SAVE", "UP/DOWN SLOT   F9/ESC/B CLOSE"},
    {"RESOLUCION Y ESCALA",
     {"ESCALA VENTANA", "PANT. COMPLETA", "ASPECTO", "ESCALA ENTERA", "HUMO (F5)",
      "FUERZA DEL HUMO", "CAPA DE NIEBLA", "APLICAR Y CERRAR"},
     "SI", "NO", "PERS.", "DETRAS", "DELANTE", "FLECHAS: CAMBIAR  F1/ESC: CERRAR",
     "NO", "TODO", "POLVO", "NIEBLA", "MAGIA", "HUMO",
     "FONDO HD", "TEXTURAS HD",
     "GUARDAR ESTADO", "OCUPADO", "VACIO",
     "ENTER/A CARGAR   S/X GUARDAR", "ARRIBA/ABAJO   F9/ESC/B CERRAR"},
    {"RESOLUTION ET ECHELLE",
     {"TAILLE FENETRE", "PLEIN ECRAN", "FORMAT", "ECHELLE ENTIERE", "FUMEE (F5)",
      "INTENSITE FUMEE", "COUCHE DE BRUME", "VALIDER / FERMER"},
     "OUI", "NON", "PERSO.", "DERRIERE", "DEVANT", "FLECHES: CHANGER  F1: FERMER",
     "NON", "TOUT", "POUSS.", "BRUME", "MAGIE", "FUMEE",
     "DECOR HD", "TEXTURES HD",
     "SAUVEGARDES", "OCCUPE", "VIDE",
     "ENTREE/A CHARGER   S/X SAUVER", "HAUT/BAS SLOT  F9/ECHAP/B FERMER"}
};

/* Name of the smoke mode (GA_SMOKE_* bits), e.g. "DUST+FOG". */
static inline const char *ga_text_smoke(const GaText *t, int mode, char *buf, size_t n)
{
    const char *d, *f, *m;
    mode &= GA_SMOKE_ALL;
    if (mode == 0) return t->off;
    if (mode == GA_SMOKE_ALL) return t->all;
    d = mode & GA_SMOKE_DUST ? t->dust : "";
    f = mode & GA_SMOKE_FOG ? t->fog : "";
    m = mode & GA_SMOKE_MAGIC ? t->magic : "";
    snprintf(buf, n, "%s%s%s%s%s", d, *d && *f ? "+" : "", f, (*d || *f) && *m ? "+" : "", m);
    return buf;
}

#endif
