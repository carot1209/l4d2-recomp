// Disposition des boutons des commandes tactiles, par jeu (touch_controls.m
// les dessine et les traduit en touches ; tests/checks_touch_layout.c vérifie
// qu'ils tiennent à l'écran sans se chevaucher).
#pragma once
#include "game_ios.h"

typedef enum {
    RT_TOUCH_JUMP,          // espace
    RT_TOUCH_CROUCH,        // Ctrl gauche
    RT_TOUCH_USE,           // E
    RT_TOUCH_PAUSE,         // Échap
    RT_TOUCH_FIRE,          // clic gauche (portail bleu, tir)
    RT_TOUCH_ALT_FIRE,      // clic droit (portail orange, tir secondaire)
    RT_TOUCH_LOOK_MODE,     // stick ou trackpad pour la caméra
    RT_TOUCH_FLAG_ERROR,    // ✗ du jeu de données des tapes au dos
    RT_TOUCH_RELOAD,        // R
    RT_TOUCH_SPRINT,        // Maj gauche (+speed)
    RT_TOUCH_FLASHLIGHT,    // F (impulse 100)
    RT_TOUCH_WEAPON_PREV,   // molette vers le haut (invprev)
    RT_TOUCH_WEAPON_NEXT,   // molette vers le bas (invnext)
    RT_TOUCH_QUICKSAVE,     // F6 (save quick)
    // L4D2 : emplacements d'inventaire, croix de la manette (360controller.cfg :
    // gauche slot3, droite slot4, bas slot5), touches 3/4/5 sans manette.
    RT_TOUCH_SLOT_THROWABLE, // grenade, cocktail Molotov, bombe artisanale
    RT_TOUCH_SLOT_MEDKIT,    // trousse de soins, défibrillateur
    RT_TOUCH_SLOT_PILLS,     // analgésiques, adrénaline
    RT_TOUCH_ACTION_COUNT
} rt_touch_action;

typedef enum { RT_TOUCH_INK, RT_TOUCH_BLUE, RT_TOUCH_ORANGE, RT_TOUCH_RED, RT_TOUCH_FLAG } rt_touch_color;

enum {
    RT_TOUCH_PORTAL = 1,    // bouton de portail : seulement sans tapes au dos (ou P2_PORTAL_BUTTONS=1)
    RT_TOUCH_DATASET = 2,   // seulement avec le jeu de données des tapes au dos
    RT_TOUCH_TOGGLE = 4,    // un appui enfonce, le suivant relâche (allumé tant qu'enfoncé)
    RT_TOUCH_AIM = 8,       // le doigt qui le tient tourne aussi la caméra en glissant
    RT_TOUCH_PAD = 16,      // seulement pour un jeu à boutons de manette (pad_buttons : L4D2)
};

// Centre : coin de la zone sûre + fraction (ax, ay) de sa taille + décalage
// (ox, oy) en points ; size : diamètre en points.
typedef struct {
    rt_touch_action action;
    const char *symbol;     // SF Symbol (NULL : disque plein, portails)
    rt_touch_color color;
    float ax, ay, ox, oy, size;
    unsigned flags;
} rt_touch_button;

// Boutons de cette disposition ; *count reçoit leur nombre.
const rt_touch_button *rt_touch_layout(rt_ios_layout layout, int *count);
// Abscisse (fraction de la zone sûre) du stick de la caméra au repos.
double rt_touch_look_rest(rt_ios_layout layout);
// Abscisse du stick au repos, gauche (déplacement) ou droit (caméra). split : moitié basse du
// portrait coupé en deux, où les deux sticks sont plus rentrés (le pouce y tient mieux).
double rt_touch_stick_rest(rt_ios_layout layout, int right, int split);
// Centre d'un bouton dans la zone (x, y, w, h).
void rt_touch_place(const rt_touch_button *b, double x, double y, double w, double h, double *cx, double *cy);

// Réglages du joueur pour un bouton (éditeur de disposition de touch_controls.m) :
// centre déplacé (moved : fx, fy en fraction de la zone sûre), échelle propre
// (0 : 1), masqué.
typedef struct { float fx, fy, scale; int moved, hidden; } rt_touch_override;
// Centre et diamètre d'un bouton avec le réglage du joueur (o : NULL pour aucun)
// et l'échelle de tous les boutons (scale), le bouton restant entier dans la zone.
void rt_touch_place_custom(const rt_touch_button *b, const rt_touch_override *o, double scale,
                           double x, double y, double w, double h, double *cx, double *cy, double *size);
// Centre (points) -> fraction de la zone, bornée à [0, 1].
void rt_touch_fraction(double cx, double cy, double x, double y, double w, double h, float *fx, float *fy);
// Échelle propre d'un bouton après n crans de -/+ (pas de 0,1, de 0,5 à 2).
float rt_touch_step_scale(float scale, int steps);
// Nom stable du bouton d'indice index de cette disposition (clé d'enregistrement) :
// nom de l'action, suivi de « .n » pour la n-ième occurrence de la même action (n > 0).
// Renvoie 0 si l'indice est hors de la disposition.
int rt_touch_button_key(rt_ios_layout layout, int index, char *out, unsigned long size);
