/*
 * ============================================================
 *  VIEW — Renderização ANSI nível arcade Nintendo
 * ============================================================
 *  Reescrito do zero para qualidade profissional. Tudo em C
 *  com ANSI puro (sem ncurses, sem dependência externa):
 *
 *  - Paredes com auto-tiling (cantos arredondados, T, blocos)
 *  - Pac-Man com 4 frames de animação e boca direcional
 *  - Fantasmas com indicador de direção, piscar branco no fim
 *  - Power pellet com respiração (radiance pulse)
 *  - Splash arcade com logo gigante e "Pressione ENTER"
 *  - Menu redesenhado com sombra 3D e seletor de mapas
 *  - HUD lateral em estilo arcade cabinet com:
 *      - Gauge gráfico do power-up (barra que diminui)
 *      - Combo grande, cards dos fantasmas com IA
 *      - Estruturas em tempo real (BST/AVL/Graph)
 *      - Barra de progresso de pellets
 *  - Bonus floats (+200, +400...) sobem suavemente
 *  - Animação de morte estendida (9 frames)
 *  - Tela de vitória com flash + benchmark de sorts
 *  - High Scores com pódio para top 3
 * ============================================================
 */

#include "pacman.h"

/* ======================== PLATAFORMA ======================== */

#ifndef _WIN32
static struct termios orig_termios;
#endif

void sleep_ms(int ms) {
#ifdef _WIN32
    Sleep(ms);
#else
    usleep(ms * 1000);
#endif
}

void enable_ansi(void) {
#ifdef _WIN32
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0;
    GetConsoleMode(hOut, &mode);
    mode |= ENABLE_VIRTUAL_TERMINAL_PROCESSING;
    SetConsoleMode(hOut, mode);
    SetConsoleOutputCP(65001);
#endif
}

int kbhit_custom(void) {
#ifdef _WIN32
    return _kbhit();
#else
    int ch = getchar();
    if (ch != EOF) { ungetc(ch, stdin); return 1; }
    return 0;
#endif
}

int getch_custom(void) {
#ifdef _WIN32
    return _getch();
#else
    return getchar();
#endif
}

int manhattan(int x1, int y1, int x2, int y2) {
    return abs(x1 - x2) + abs(y1 - y2);
}

/* ======================== TERMINAL ======================== */

static void move_cursor(int x, int y) { printf("\033[%d;%dH", y + 1, x + 1); }
static void hide_cursor(void)         { printf("\033[?25l"); }
static void show_cursor(void)         { printf("\033[?25h"); }
static void reset_cursor(void)        { printf("\033[H"); }

void view_clear(void) { printf("\033[2J\033[H"); }
void view_flush(void) { fflush(stdout); }

void view_init(void) {
    enable_ansi();
    setvbuf(stdout, NULL, _IOFBF, 1 << 20);
#ifndef _WIN32
    tcgetattr(STDIN_FILENO, &orig_termios);
    struct termios raw = orig_termios;
    raw.c_lflag &= ~(ICANON | ECHO);
    raw.c_cc[VMIN] = 0;
    raw.c_cc[VTIME] = 0;
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw);
    fcntl(STDIN_FILENO, F_SETFL, O_NONBLOCK);
#endif
    hide_cursor();
    printf("\033[40m"); /* fundo preto */
}

void view_cleanup(void) {
    show_cursor();
    printf(CLR_RESET "\033[49m");
#ifndef _WIN32
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &orig_termios);
#endif
}

/* ======================== PRIMITIVAS ======================== */

static void print_abs(int col, int row, const char *color, const char *str) {
    move_cursor(col, row);
    printf("%s%s%s", color, str, CLR_RESET);
}

static void clear_rect(int col, int row, int w, int h) {
    for (int dy = 0; dy < h; dy++) {
        move_cursor(col, row + dy);
        for (int dx = 0; dx < w; dx++) printf(" ");
    }
}

/* ======================== AUTO-TILING DA PAREDE ======================== */
/*
 * O tile da parede é escolhido com base nos vizinhos cardeais.
 * Resultado: cantos arredondados, blocos sólidos e linhas — o
 * labirinto fica parecido com o gabinete original do Pac-Man,
 * em vez de "▓▓" repetido.
 */

static int is_wall_or_door(GameModel *m, int x, int y) {
    if (x < 0 || x >= MAP_W || y < 0 || y >= MAP_H) return 1; /* fora = parede */
    int t = m->grid[y][x];
    return (t == TILE_WALL || t == TILE_DOOR);
}

static const char *wall_glyph(GameModel *m, int x, int y) {
    int u = is_wall_or_door(m, x, y - 1);
    int d = is_wall_or_door(m, x, y + 1);
    int l = is_wall_or_door(m, x - 1, y);
    int r = is_wall_or_door(m, x + 1, y);

    /* Núcleo: cercado em todos os lados → bloco sólido */
    if (u && d && l && r) return "██";

    /* Lados (T-junções) → bloco sólido pra vedar */
    if (u && d && (l || r)) return "██";
    if (l && r && (u || d)) return "██";

    /* Cantos arredondados (estilo arcade) */
    if (d && r && !u && !l) return "╭─";
    if (d && l && !u && !r) return "─╮";
    if (u && r && !d && !l) return "╰─";
    if (u && l && !d && !r) return "─╯";

    /* Linhas finas isoladas */
    if (l && r) return "──";
    if (u && d) return "││";

    /* Ponta única */
    if (l)         return "─ ";
    if (r)         return " ─";
    if (u || d)    return "││";

    return "██";
}

/* ======================== CÉLULAS DO MAPA ======================== */

void view_draw_cell(GameModel *m, int x, int y) {
    int tile = m->grid[y][x];
    int sx = OFFSET_X + x * CELL_W;
    int sy = OFFSET_Y + y;
    move_cursor(sx, sy);

    switch (tile) {
        case TILE_WALL: {
            const char *g = wall_glyph(m, x, y);
            printf("%s%s%s", CLR_WALL, g, CLR_RESET);
            break;
        }
        case TILE_PELLET:
            printf("%s ·%s", CLR_PELLET, CLR_RESET);
            break;
        case TILE_POWER: {
            /* Power pellet "respira" em 4 fases visuais */
            int ph = (m->frame_count / 3) % 8;
            const char *glyph; const char *color;
            if      (ph < 2) { glyph = " •"; color = CLR_POWER; }
            else if (ph < 4) { glyph = " ●"; color = CLR_POWER; }
            else if (ph < 6) { glyph = " ◉"; color = CLR_ORANGE; }
            else             { glyph = " ●"; color = CLR_POWER; }
            printf("%s%s%s", color, glyph, CLR_RESET);
            break;
        }
        case TILE_DOOR:
            printf("%s══%s", CLR_DOOR, CLR_RESET);
            break;
        case TILE_SPEED: {
            int ph = (m->frame_count / 4) % 2;
            printf("%s%s%s", "\033[38;5;226;1m", ph ? " »" : " ›", CLR_RESET);
            break;
        }
        case TILE_SHIELD: {
            int ph = (m->frame_count / 4) % 2;
            printf("%s%s%s", "\033[38;5;51;1m", ph ? " ◈" : " ◇", CLR_RESET);
            break;
        }
        case TILE_FREEZE: {
            int ph = (m->frame_count / 4) % 2;
            printf("%s%s%s", "\033[38;5;159;1m", ph ? " ❄" : " *", CLR_RESET);
            break;
        }
        case TILE_MAGNET: {
            int ph = (m->frame_count / 4) % 2;
            printf("%s%s%s", "\033[38;5;213;1m", ph ? " \xe2\x8a\x95" : " \xe2\x8a\x97", CLR_RESET);
            break;
        }
        case TILE_INVIS: {
            int ph = (m->frame_count / 4) % 2;
            printf("%s%s%s", "\033[38;5;147;1m", ph ? " ◎" : " ○", CLR_RESET);
            break;
        }
        case TILE_EMPTY:
        default:
            printf("  ");
            break;
    } /* end switch */
} /* end view_draw_cell */

void view_draw_map(GameModel *m) {
    for (int y = 0; y < MAP_H; y++)
        for (int x = 0; x < MAP_W; x++)
            view_draw_cell(m, x, y);

    /* Moldura externa em estilo arcade cabinet */
    int left   = OFFSET_X - 2;
    int top    = OFFSET_Y - 1;
    int right  = OFFSET_X + MAP_W * CELL_W;
    int bottom = OFFSET_Y + MAP_H;

    move_cursor(left, top);
    printf("%s╔", CLR_WALL_HI);
    for (int i = 0; i < MAP_W * CELL_W + 2; i++) printf("═");
    printf("╗%s", CLR_RESET);

    for (int row = top + 1; row < bottom + 1; row++) {
        move_cursor(left,      row);  printf("%s║%s", CLR_WALL_HI, CLR_RESET);
        move_cursor(right + 1, row);  printf("%s║%s", CLR_WALL_HI, CLR_RESET);
    }

    move_cursor(left, bottom + 1);
    printf("%s╚", CLR_WALL_HI);
    for (int i = 0; i < MAP_W * CELL_W + 2; i++) printf("═");
    printf("╝%s", CLR_RESET);
}

/* ======================== ENTIDADES — PAC-MAN ======================== */

static const char *pacman_sprite(GameModel *m) {
    int anim = (m->frame_count / 3) % 4;
    int dx = m->current_dx, dy = m->current_dy;
    if (dx == 0 && dy == 0) dx = 1; /* parado: olha p/ direita */

    if (anim == 0) return "●●";

    if (anim == 1 || anim == 3) {
        if (dx > 0)  return "ᗧ•";
        if (dx < 0)  return "•ᗤ";
        if (dy < 0)  return "ᗢ ";
        return "ᗣ ";
    }

    if (dx > 0)  return "ᗧ ";
    if (dx < 0)  return " ᗤ";
    if (dy < 0)  return "ᗢ ";
    return "ᗣ ";
}

/* ======================== ENTIDADES — FANTASMAS ======================== */

static const char *ghost_sprite(Ghost *g, int frame) {
    if (g->vulnerable) {
        return (frame % 6 < 3) ? "ᗣ▒" : "◌◌";
    }
    if (g->e.dx > 0)  return "ᗣ›";
    if (g->e.dx < 0)  return "‹ᗣ";
    if (g->e.dy < 0)  return "ᗣˆ";
    if (g->e.dy > 0)  return "ᗣˇ";
    return "ᗣ ";
}

static const char *ghost_color(int i, Ghost *g, int frame) {
    if (g->vulnerable) {
        return (frame % 8 < 4) ? CLR_VULN : CLR_VULN2;
    }
    switch (i) {
        case 0: return CLR_BLINKY;
        case 1: return CLR_PINKY;
        case 2: return CLR_INKY;
        case 3: return CLR_CLYDE;
    }
    return CLR_RESET;
}

void view_draw_entities(GameModel *m) {
    for (int i = 0; i < GHOSTS; i++) {
        if (m->ghosts[i].in_house && m->ghosts[i].release_timer > 0) continue;
        Ghost *g = &m->ghosts[i];
        move_cursor(OFFSET_X + g->e.x * CELL_W, OFFSET_Y + g->e.y);
        printf("%s%s%s", ghost_color(i, g, m->frame_count),
               ghost_sprite(g, m->frame_count), CLR_RESET);
    }
    move_cursor(OFFSET_X + m->pacman.x * CELL_W, OFFSET_Y + m->pacman.y);
    if (m->invis_timer > 0) {
        /* Pisca com cor fantasma para indicar invisibilidade */
        int blink = (m->frame_count / 3) % 2;
        const char *invis_clr = blink ? "\033[38;5;147;1m" : "\033[38;5;55m";
        printf("%s%s%s", invis_clr, pacman_sprite(m), CLR_RESET);
    } else {
        printf("%s%s%s", CLR_PACMAN, pacman_sprite(m), CLR_RESET);
    }
}

void view_erase_entities(GameModel *m) {
    /* Apaga Pac-Man na posição anterior */
    move_cursor(OFFSET_X + m->pac_prev_x * CELL_W, OFFSET_Y + m->pac_prev_y);
    printf("  ");
    view_draw_cell(m, m->pac_prev_x, m->pac_prev_y);

    /* Apaga fantasmas nas posições anteriores */
    for (int i = 0; i < GHOSTS; i++) {
        if (m->ghosts[i].in_house && m->ghosts[i].release_timer > 0) continue;
        move_cursor(OFFSET_X + m->ghost_prev_x[i] * CELL_W, OFFSET_Y + m->ghost_prev_y[i]);
        printf("  ");
        view_draw_cell(m, m->ghost_prev_x[i], m->ghost_prev_y[i]);
    }
}

/* ======================== HEADER SUPERIOR ======================== */

static void view_draw_header(GameModel *m) {
    int center = OFFSET_X + MAP_W * CELL_W / 2;

    /* 1UP */
    move_cursor(OFFSET_X, 1);
    printf("%s 1UP %s", CLR_DIM, CLR_RESET);
    move_cursor(OFFSET_X + 1, 2);
    printf("%s%6d%s", CLR_SCORE, m->score, CLR_RESET);

    /* HIGH SCORE central */
    move_cursor(center - 6, 1);
    printf("%sHIGH SCORE%s", CLR_DIM, CLR_RESET);
    move_cursor(center - 3, 2);
    printf("%s%6d%s", CLR_TITLE, m->high_score, CLR_RESET);

    /* NIVEL à direita */
    int right = OFFSET_X + MAP_W * CELL_W - 8;
    move_cursor(right, 1);
    printf("%sNIVEL%s", CLR_DIM, CLR_RESET);
    move_cursor(right + 1, 2);
    printf("%s  %02d %s", CLR_CYAN, m->level, CLR_RESET);

    /* Separador fino */
    move_cursor(OFFSET_X - 2, 3);
    printf("%s", CLR_DIM2);
    for (int i = 0; i < MAP_W * CELL_W + 4; i++) printf("─");
    printf("%s", CLR_RESET);

    /* Linha de vidas + badge auto-play */
    move_cursor(OFFSET_X, 4);
    for (int i = 0; i < MAP_W * CELL_W; i++) printf(" ");
    move_cursor(OFFSET_X, 4);
    printf("%sVIDAS%s ", CLR_DIM, CLR_RESET);
    for (int i = 0; i < m->lives - 1 && i < 5; i++)
        printf("%sᗧ %s", CLR_PACMAN, CLR_RESET);

    if (m->auto_play) {
        move_cursor(center - 7, 4);
        int blink = (m->frame_count / 8) % 2;
        if (blink)
            printf("%s ▶ AUTO-PLAY ◀ %s", CLR_AUTO_TAG, CLR_RESET);
        else
            printf("%s   AUTO-PLAY   %s", CLR_GREEN, CLR_RESET);
    }
}

/* ======================== PAINEL LATERAL (arcade cabinet) ======================== */

#define PANEL_X  (OFFSET_X + MAP_W * CELL_W + 4)
#define PANEL_W  22

static void panel_top(int row) {
    move_cursor(PANEL_X, row);
    printf("%s╭", CLR_PANEL_BORDER);
    for (int i = 0; i < PANEL_W - 2; i++) printf("─");
    printf("╮%s", CLR_RESET);
}

static void panel_bottom(int row) {
    move_cursor(PANEL_X, row);
    printf("%s╰", CLR_PANEL_BORDER);
    for (int i = 0; i < PANEL_W - 2; i++) printf("─");
    printf("╯%s", CLR_RESET);
}

static void panel_sep(int row) {
    move_cursor(PANEL_X, row);
    printf("%s├", CLR_PANEL_BORDER);
    for (int i = 0; i < PANEL_W - 2; i++) printf("─");
    printf("┤%s", CLR_RESET);
}

static void panel_text(int row, const char *color, const char *text) {
    move_cursor(PANEL_X, row);
    printf("%s│%s", CLR_PANEL_BORDER, CLR_RESET);
    move_cursor(PANEL_X + 1, row);
    printf("                    "); /* limpa */
    move_cursor(PANEL_X + 2, row);
    printf("%s%s%s", color, text, CLR_RESET);
    move_cursor(PANEL_X + PANEL_W - 1, row);
    printf("%s│%s", CLR_PANEL_BORDER, CLR_RESET);
}

static void panel_header(int row, const char *text) {
    move_cursor(PANEL_X, row);
    printf("%s│%s", CLR_PANEL_BORDER, CLR_RESET);
    move_cursor(PANEL_X + 1, row);
    printf("%s%s", CLR_SEL_BG, CLR_PANEL_HDR);
    int len = (int)strlen(text);
    int pad = (PANEL_W - 2 - len) / 2;
    if (pad < 0) pad = 0;
    for (int i = 0; i < pad; i++) printf(" ");
    printf("%s", text);
    int rem = PANEL_W - 2 - pad - len;
    if (rem < 0) rem = 0;
    for (int i = 0; i < rem; i++) printf(" ");
    printf("%s", CLR_RESET);
    move_cursor(PANEL_X + PANEL_W - 1, row);
    printf("%s│%s", CLR_PANEL_BORDER, CLR_RESET);
}

/* Gauge horizontal (barra que vai diminuindo) */
static void panel_gauge(int row, const char *label, int value, int max, const char *color) {
    move_cursor(PANEL_X, row);
    printf("%s│%s ", CLR_PANEL_BORDER, CLR_RESET);
    printf("%s%-5s%s ", CLR_DIM, label, CLR_RESET);

    int bar_w = PANEL_W - 10;
    int filled = (max > 0) ? (value * bar_w) / max : 0;
    if (filled < 0)      filled = 0;
    if (filled > bar_w)  filled = bar_w;

    printf("%s", color);
    for (int i = 0; i < filled; i++)         printf("█");
    printf("%s", CLR_DIM2);
    for (int i = filled; i < bar_w; i++)     printf("░");
    printf("%s ", CLR_RESET);

    move_cursor(PANEL_X + PANEL_W - 1, row);
    printf("%s│%s", CLR_PANEL_BORDER, CLR_RESET);
}

/* Card de fantasma: cor + sprite + nome + algoritmo */
static void panel_ghost_card(int row, const char *clr, const char *name, const char *ai) {
    move_cursor(PANEL_X, row);
    printf("%s│%s ", CLR_PANEL_BORDER, CLR_RESET);
    printf("%sᗣ%s %s%-7s%s %s%-8s%s",
           clr, CLR_RESET,
           clr, name, CLR_RESET,
           CLR_DIM, ai, CLR_RESET);
    move_cursor(PANEL_X + PANEL_W - 1, row);
    printf("%s│%s", CLR_PANEL_BORDER, CLR_RESET);
}

void view_draw_side_panel(GameModel *m) {
    int r = OFFSET_Y - 1;

    panel_top(r++);
    panel_header(r++, "PAC-MAN  ARCADE");
    panel_sep(r++);

    /* ---- Power gauge ---- */
    panel_header(r++, "POWER");
    if (m->power_timer > 0) {
        char buf[48];
        snprintf(buf, sizeof(buf), "%2ds restante", m->power_timer / 12);
        panel_text(r++, CLR_POWER, buf);
        panel_gauge(r++, "GAUGE", m->power_timer, POWER_TIME, CLR_POWER);
    } else {
        panel_text(r++, CLR_DIM, "inativo");
        panel_gauge(r++, "GAUGE", 0, POWER_TIME, CLR_POWER);
    }
    panel_sep(r++);

    /* ---- Combo grande ---- */
    {
        panel_header(r++, "COMBO");
        char buf[48];
        if (m->ghost_eat_combo > 0)
            snprintf(buf, sizeof(buf), " x%d  +%d pts",
                     m->ghost_eat_combo, 200 << (m->ghost_eat_combo - 1));
        else
            snprintf(buf, sizeof(buf), " x0  (sem combo)");
        panel_text(r++, m->ghost_eat_combo > 0 ? CLR_ORANGE : CLR_DIM, buf);
    }
    panel_sep(r++);

    /* ---- Cards dos fantasmas ---- */
    panel_header(r++, "FANTASMAS / IA");
    panel_ghost_card(r++, CLR_BLINKY, "Blinky", "Dijkstra");
    panel_ghost_card(r++, CLR_PINKY,  "Pinky",  "BFS");
    panel_ghost_card(r++, CLR_INKY,   "Inky",   "DFS");
    panel_ghost_card(r++, CLR_CLYDE,  "Clyde",  "Manhatt.");
    panel_sep(r++);

    /* ---- Poderes Ativos ---- */
    {
        panel_header(r++, "PODERES ATIVOS");
        char buf[48];

        /* Speed */
        if (m->speed_timer > 0) {
            snprintf(buf, sizeof(buf), " \xc2\xbb SPEED  %ds",
                     (m->speed_timer * FRAME_MS) / 1000);
            panel_text(r++, "\033[38;5;226;1m", buf);
            panel_gauge(r++, "SPD", m->speed_timer, SPEED_DURATION, "\033[38;5;226;1m");
        } else {
            panel_text(r++, CLR_DIM, " » speed: --");
        }

        /* Shield */
        if (m->shield_active) {
            panel_text(r++, "\033[38;5;51;1m", " \xe2\x97\x88 SHIELD ATIVO");
        } else {
            panel_text(r++, CLR_DIM, " \xe2\x97\x87 shield: --");
        }

        /* Freeze */
        if (m->freeze_timer > 0) {
            snprintf(buf, sizeof(buf), " * FREEZE  %ds",
                     (m->freeze_timer * FRAME_MS) / 1000);
            panel_text(r++, "\033[38;5;159;1m", buf);
            panel_gauge(r++, "FRZ", m->freeze_timer, FREEZE_DURATION, "\033[38;5;159;1m");
        } else {
            panel_text(r++, CLR_DIM, " * freeze: --");
        }

        /* Invisibilidade */
        if (m->invis_timer > 0) {
            snprintf(buf, sizeof(buf), " \xe2\x97\x8e INVIS  %ds",
                     (m->invis_timer * FRAME_MS) / 1000);
            panel_text(r++, "\033[38;5;147;1m", buf);
            panel_gauge(r++, "INV", m->invis_timer, PU_INVIS_FRAMES, "\033[38;5;147;1m");
        } else {
            panel_text(r++, CLR_DIM, " \xe2\x97\x8e invis: --");
        }
    }
    panel_sep(r++);

    /* ---- Frenezi ---- */
    {
        panel_header(r++, "FRENEZI");
        char buf[48];
        if (m->frenzy_timer > 0) {
            snprintf(buf, sizeof(buf), " x%d  %d frames", m->frenzy_multiplier, m->frenzy_timer);
            panel_text(r++, CLR_TITLE_ALT, buf);
            panel_gauge(r++, "FRZ", m->frenzy_timer, FRENZY_DURATION, CLR_TITLE);
        } else {
            int streak_pct = (m->power_streak * 100) / (FRENZY_THRESHOLD + 1);
            snprintf(buf, sizeof(buf), " streak: %d/%d", m->power_streak, FRENZY_THRESHOLD);
            panel_text(r++, CLR_DIM, buf);
            panel_gauge(r++, "STK", streak_pct, 100, CLR_ORANGE);
        }
    }
    panel_sep(r++);

    /* ---- Scatter ---- */
    {
        panel_header(r++, "SCATTER");
        char buf[48];
        if (m->scatter_timer > 0) {
            snprintf(buf, sizeof(buf), " ativo: %d frames", m->scatter_timer);
            panel_text(r++, CLR_VULN, buf);
        } else {
            snprintf(buf, sizeof(buf), " cooldown: %d", m->scatter_cooldown);
            panel_text(r++, CLR_DIM, buf);
        }
        /* Elroy badge */
        if (m->elroy_active) {
            panel_text(r++, CLR_BLINKY, " ELROY! Blinky+veloz");
        } else {
            panel_text(r++, CLR_DIM, " Blinky normal");
        }
    }
    panel_sep(r++);

    /* ---- Fruta ---- */
    {
        panel_header(r++, "FRUTA BONUS");
        char buf[48];
        if (m->fruit_type != FRUIT_NONE) {
            snprintf(buf, sizeof(buf), "%s %d pts  t=%d",
                     model_fruit_symbol(m->fruit_type),
                     model_fruit_score(m->fruit_type),
                     m->fruit_timer);
            panel_text(r++, model_fruit_color(m->fruit_type), buf);
        } else {
            snprintf(buf, sizeof(buf), " coletadas: %d", m->fruits_eaten);
            panel_text(r++, CLR_DIM, buf);
        }
    }
    panel_sep(r++);
    {
        char buf[48];
        snprintf(buf, sizeof(buf), "BST  h=%-2d  n=%-3d",
                 bst_height(m->score_tree), bst_count(m->score_tree));
        panel_text(r++, CLR_CYAN, buf);

        snprintf(buf, sizeof(buf), "AVL  h=%-2d  b=%-2d",
                 avl_height(m->powerup_tree), avl_balance_factor(m->powerup_tree));
        panel_text(r++, CLR_CYAN, buf);

        int edges = 0;
        if (m->maze_graph) {
            for (int i = 0; i < m->maze_graph->num_vertices; i++) {
                AdjNode *cur = m->maze_graph->adj_list[i];
                while (cur) { edges++; cur = cur->next; }
            }
        }
        snprintf(buf, sizeof(buf), "Graph  E=%-4d", edges);
        panel_text(r++, CLR_CYAN, buf);
    }
    panel_sep(r++);

    /* ---- DOTS ---- */
    panel_header(r++, "DOTS");
    panel_gauge(r++, "MAP",
                m->total_pellets - m->pellets_left,
                m->total_pellets > 0 ? m->total_pellets : 1,
                CLR_PELLET);
    {
        char buf[48];
        snprintf(buf, sizeof(buf), "restam: %d", m->pellets_left);
        panel_text(r++, CLR_PELLET, buf);
    }
    panel_sep(r++);

    /* ---- Auto-play stats ---- */
    if (m->auto_play) {
        panel_header(r++, "AUTO-PLAY");
        char buf[48];
        snprintf(buf, sizeof(buf), "pellets:  %3d", m->auto_pellets_eaten);
        panel_text(r++, CLR_AUTO_TAG, buf);
        snprintf(buf, sizeof(buf), "ghosts :  %3d", m->auto_ghosts_eaten);
        panel_text(r++, CLR_AUTO_TAG, buf);
        char st[16];
        strncpy(st, m->auto_status, 14); st[14] = '\0';
        snprintf(buf, sizeof(buf), "modo: %s", st);
        panel_text(r++, CLR_GREEN, buf);
        panel_sep(r++);
    }

    /* ---- Atalhos ---- */
    panel_header(r++, "CONTROLES");
    panel_text(r++, CLR_DIM, "WASD/setas mover");
    panel_text(r++, CLR_DIM, "P  pausar");
    panel_text(r++, CLR_DIM, "Q  sair");

    panel_bottom(r);
}

void view_draw_hud(GameModel *m) {
    view_draw_header(m);
    view_draw_side_panel(m);
}

/* ======================== MENSAGENS NO MAPA ======================== */

void view_draw_ready(void) {
    int col = OFFSET_X + (MAP_W * CELL_W / 2) - 6;
    int row = OFFSET_Y + 17;
    move_cursor(col, row);
    printf("%s┌────────────┐%s", CLR_READY, CLR_RESET);
    move_cursor(col, row + 1);
    printf("%s│   READY!   │%s", CLR_READY, CLR_RESET);
    move_cursor(col, row + 2);
    printf("%s└────────────┘%s", CLR_READY, CLR_RESET);
}

void view_clear_ready(void) {
    int col = OFFSET_X + (MAP_W * CELL_W / 2) - 6;
    int row = OFFSET_Y + 17;
    for (int dy = 0; dy < 3; dy++) {
        move_cursor(col, row + dy);
        printf("              ");
    }
}

/* ======================== ANIMAÇÃO DE MORTE ======================== */

void view_draw_death_anim(GameModel *m, int frame) {
    const char *frames[] = {
        "ᗧ ", "◔ ", "◑ ", "◕ ", "● ", "◉ ", "○ ", "· ", "  "
    };
    int idx = frame / 2;
    if (idx >= 9) idx = 8;
    const char *colors[] = {
        CLR_PACMAN, CLR_PACMAN, CLR_PACMAN_SHADOW, CLR_ORANGE,
        CLR_ORANGE, CLR_GAMEOVER, CLR_GAMEOVER, CLR_DIM, CLR_DIM
    };
    move_cursor(OFFSET_X + m->pacman.x * CELL_W, OFFSET_Y + m->pacman.y);
    printf("%s%s%s", colors[idx], frames[idx], CLR_RESET);
}

/* ======================== BONUS FLOATS ======================== */

void view_draw_bonus(GameModel *m) {
    if (m->bonus_timer <= 0 || m->bonus_points <= 0) return;
    int sx = OFFSET_X + m->bonus_x * CELL_W;
    int sy = OFFSET_Y + m->bonus_y - (6 - m->bonus_timer) / 2;
    if (sy < OFFSET_Y) sy = OFFSET_Y;
    move_cursor(sx, sy);
    const char *col = (m->bonus_points >= 800)  ? CLR_TITLE :
                      (m->bonus_points >= 400)  ? CLR_ORANGE :
                      (m->bonus_points >= 200)  ? CLR_CYAN :
                                                  CLR_GREEN;
    printf("%s+%d%s", col, m->bonus_points, CLR_RESET);
}

/* ======================== FRUTA BÔNUS ======================== */

/* Forward declaration (definida mais abaixo) */
static void draw_box_shadow(int col, int row, int w, int h);

void view_draw_fruit(GameModel *m) {
    if (m->fruit_type == FRUIT_NONE) return;
    int sx = OFFSET_X + m->fruit_x * CELL_W;
    int sy = OFFSET_Y + m->fruit_y;

    /* Pisca quando restam menos de 60 frames */
    if (m->fruit_timer < 60 && (m->frame_count / 4) % 2 == 0) return;

    move_cursor(sx, sy);
    printf("%s%s%s", model_fruit_color(m->fruit_type),
                     model_fruit_symbol(m->fruit_type),
                     CLR_RESET);
}

/* ======================== INDICADOR DE FRENEZI ======================== */

void view_draw_frenzy_indicator(GameModel *m) {
    if (m->frenzy_timer <= 0) return;

    int center = OFFSET_X + MAP_W * CELL_W / 2;
    int row = OFFSET_Y - 2;

    /* Barra de frenezi piscante */
    int blink = (m->frame_count / 4) % 2;
    const char *clr = blink ? CLR_TITLE : CLR_TITLE_ALT;

    move_cursor(center - 10, row);
    printf("%s ★ FRENEZI  x%d ★ %s", clr, m->frenzy_multiplier, CLR_RESET);

    /* Barinha de progresso abaixo */
    move_cursor(center - 8, row + 1);
    int bar = (m->frenzy_timer * 16) / FRENZY_DURATION;
    printf("%s[", clr);
    for (int i = 0; i < bar; i++)  printf("█");
    for (int i = bar; i < 16; i++) printf("░");
    printf("]%s", CLR_RESET);
}

/* ======================== INDICADOR DE SCATTER ======================== */

void view_draw_scatter_indicator(GameModel *m) {
    if (m->scatter_timer <= 0) return;

    int center = OFFSET_X + MAP_W * CELL_W / 2;
    int row = OFFSET_Y + MAP_H + 1;

    int blink = (m->frame_count / 5) % 2;
    const char *clr = blink ? CLR_VULN : CLR_VULN2;
    move_cursor(center - 9, row);
    printf("%s ⚠ SCATTER! Fantasmas fugindo ⚠ %s", clr, CLR_RESET);
}

/* ======================== MENSAGEM DE POWER-UP ======================== */

void view_draw_powerup_message(GameModel *m) {
    if (m->powerup_message_timer <= 0) return;

    /* Escolhe cor e ícone por tipo de mensagem */
    const char *clr   = CLR_TITLE;
    const char *icon  = "★";
    const char *msg   = m->powerup_message;

    if (msg[0] == 'S' && msg[1] == 'P') { clr = "\033[38;5;226;1m"; icon = "»"; } /* SPEED  */
    if (msg[0] == 'S' && msg[1] == 'H') { clr = "\033[38;5;51;1m";  icon = "◈"; } /* SHIELD */
    if (msg[0] == 'F')                  { clr = "\033[38;5;159;1m"; icon = "❄"; } /* FREEZE */
    if (msg[0] == 'M')                  { clr = "\033[38;5;213;1m"; icon = "⊕"; } /* MAGNET */

    /* Pisca e sobe levemente conforme o timer cai */
    int blink = (m->powerup_message_timer / 6) % 2;
    if (!blink) return;

    int cx = OFFSET_X + MAP_W * CELL_W / 2 - 6;
    int cy = OFFSET_Y + 14;  /* centro vertical do mapa */

    move_cursor(cx, cy);
    printf("%s %s  %s  %s %s", clr, icon, msg, icon, CLR_RESET);
}

/* ======================== TELA DE ESTATÍSTICAS ======================== */

void view_draw_stats(GameModel *m) {
    int W = 54, H = 20;
    int cx = OFFSET_X + (MAP_W * CELL_W - W) / 2;
    int cy = OFFSET_Y + (MAP_H - H) / 2 - 2;

    draw_box_shadow(cx, cy, W, H);
    print_abs(cx + 12, cy + 2, CLR_TITLE, "★  ESTATÍSTICAS DA PARTIDA  ★");

    int r = cy + 4;
    int lx = cx + 4;

    /* Pontuação */
    move_cursor(lx, r++);
    printf("%sPONTUAÇÃO FINAL%s   %s%d%s", CLR_DIM, CLR_RESET, CLR_SCORE, m->score, CLR_RESET);
    move_cursor(lx, r++);
    printf("%sHIGH SCORE%s        %s%d%s", CLR_DIM, CLR_RESET, CLR_TITLE, m->high_score, CLR_RESET);
    r++;

    /* Pellets */
    int pct_pellets = m->total_pellets > 0
                      ? (m->stat_pellets_eaten * 100) / m->total_pellets : 0;
    move_cursor(lx, r++);
    printf("%sPellets comidos%s   %s%d%s / %d  (%d%%)",
           CLR_DIM, CLR_RESET, CLR_PELLET, m->stat_pellets_eaten,
           CLR_RESET, m->total_pellets, pct_pellets);

    /* Gauge de pellets */
    move_cursor(lx, r++);
    printf("%s[", CLR_PELLET);
    int bar = (pct_pellets * 30) / 100;
    for (int i = 0; i < bar; i++)  printf("█");
    for (int i = bar; i < 30; i++) printf("░");
    printf("]%s", CLR_RESET);
    r++;

    /* Fantasmas */
    move_cursor(lx, r++);
    printf("%sFantasmas comidos%s %s%d%s", CLR_DIM, CLR_RESET, CLR_BLINKY, m->stat_ghosts_eaten, CLR_RESET);

    /* Frutas */
    move_cursor(lx, r++);
    printf("%sFrutas coletadas%s  %s%d%s", CLR_DIM, CLR_RESET, CLR_ORANGE, m->fruits_eaten, CLR_RESET);

    /* Power pellets */
    move_cursor(lx, r++);
    printf("%sPower pellets%s     %s%d%s", CLR_DIM, CLR_RESET, CLR_POWER, m->stat_power_used, CLR_RESET);

    /* Mortes */
    move_cursor(lx, r++);
    printf("%sMortes%s            %s%d%s", CLR_DIM, CLR_RESET,
           m->stat_deaths == 0 ? CLR_GREEN : CLR_GAMEOVER, m->stat_deaths, CLR_RESET);
    r++;

    /* Tempo */
    int total_sec = (m->stat_frames * FRAME_MS) / 1000;
    int minutes = total_sec / 60;
    int seconds = total_sec % 60;
    move_cursor(lx, r++);
    printf("%sTempo de jogo%s     %s%02d:%02d%s", CLR_DIM, CLR_RESET, CLR_CYAN, minutes, seconds, CLR_RESET);

    /* Nível atingido */
    move_cursor(lx, r++);
    printf("%sNível atingido%s    %s%d%s", CLR_DIM, CLR_RESET, CLR_CYAN, m->level, CLR_RESET);

    /* Nota/Grade */
    r++;
    const char *grade;
    const char *gclr;
    int g_score = m->score + m->stat_ghosts_eaten * 50
                  - m->stat_deaths * 200 + m->fruits_eaten * 100;
    if      (g_score >= 8000) { grade = "S+  LENDÁRIO!";  gclr = CLR_TITLE; }
    else if (g_score >= 5000) { grade = "S   EXCELENTE!"; gclr = CLR_TITLE; }
    else if (g_score >= 3000) { grade = "A   ÓTIMO!";     gclr = CLR_GREEN; }
    else if (g_score >= 1500) { grade = "B   BOM";        gclr = CLR_CYAN; }
    else if (g_score >= 500)  { grade = "C   REGULAR";    gclr = CLR_MAGENTA; }
    else                      { grade = "D   TREINAR!";   gclr = CLR_GAMEOVER; }
    move_cursor(lx, r);
    printf("%sGRADE%s             %s%s%s", CLR_DIM, CLR_RESET, gclr, grade, CLR_RESET);

    view_flush();
}

void view_draw_game(GameModel *m) {
    reset_cursor();
    view_draw_map(m);
    view_draw_hud(m);
    view_draw_entities(m);
    view_flush();
}

/* ======================== CAIXAS DECORATIVAS ======================== */

static void draw_box_double(int col, int row, int w, int h, const char *color) {
    move_cursor(col, row);
    printf("%s╔", color);
    for (int i = 0; i < w - 2; i++) printf("═");
    printf("╗%s", CLR_RESET);

    for (int r = row + 1; r < row + h - 1; r++) {
        move_cursor(col, r);             printf("%s║%s", color, CLR_RESET);
        move_cursor(col + w - 1, r);     printf("%s║%s", color, CLR_RESET);
    }

    move_cursor(col, row + h - 1);
    printf("%s╚", color);
    for (int i = 0; i < w - 2; i++) printf("═");
    printf("╝%s", CLR_RESET);
}

static void draw_box_round(int col, int row, int w, int h, const char *color) {
    move_cursor(col, row);
    printf("%s╭", color);
    for (int i = 0; i < w - 2; i++) printf("─");
    printf("╮%s", CLR_RESET);

    for (int r = row + 1; r < row + h - 1; r++) {
        move_cursor(col, r);             printf("%s│%s", color, CLR_RESET);
        move_cursor(col + w - 1, r);     printf("%s│%s", color, CLR_RESET);
    }

    move_cursor(col, row + h - 1);
    printf("%s╰", color);
    for (int i = 0; i < w - 2; i++) printf("─");
    printf("╯%s", CLR_RESET);
}

/* Caixa com sombra (efeito 3D) — usada em menu/splash/scores/help */
static void draw_box_shadow(int col, int row, int w, int h) {
    /* Sombra abaixo/direita */
    for (int r = row + 1; r < row + h; r++) {
        move_cursor(col + w, r);
        printf("%s ▓%s", CLR_DIM2, CLR_RESET);
    }
    move_cursor(col + 1, row + h);
    printf("%s", CLR_DIM2);
    for (int i = 0; i < w + 1; i++) printf("▓");
    printf("%s", CLR_RESET);

    draw_box_double(col, row, w, h, CLR_WALL_HI);
    if (w >= 6 && h >= 6)
        draw_box_round(col + 1, row + 1, w - 2, h - 2, CLR_PANEL_BORDER);
}

static void draw_divider(int col, int row, int w) {
    move_cursor(col, row);
    printf("%s╠", CLR_WALL_HI);
    for (int i = 0; i < w - 2; i++) printf("═");
    printf("╣%s", CLR_RESET);
}

/* ======================== SPLASH ARCADE ======================== */
/*
 * Tela inicial estilo arcade clássico: logo gigante, tabela de
 * pontos, atract-mode (Pac-Man fugindo dos fantasmas) e
 * "PRESSIONE ENTER" piscando. Qualquer tecla avança ao menu.
 */
void view_draw_splash(GameModel *m) {
    static int drawn = 0;
    
    if (!drawn) {
        view_clear();
        drawn = 1;
        reset_cursor();
    }

    int W = 74, H = 28;
    int bx = 4, by = 1;
    
    if (!drawn) {
        draw_box_shadow(bx, by, W, H);

        /* Logo centralizado */
        int cy = by + 3;
        int logo_x = bx + (W - 60) / 2;
        print_abs(logo_x, cy,   CLR_TITLE,     "██████╗  █████╗  ██████╗      ███╗   ███╗ █████╗ ███╗   ██╗");
        print_abs(logo_x, cy+1, CLR_TITLE,     "██╔══██╗██╔══██╗██╔════╝      ████╗ ████║██╔══██╗████╗  ██║");
        print_abs(logo_x, cy+2, CLR_TITLE_ALT, "██████╔╝███████║██║           ██╔████╔██║███████║██╔██╗ ██║");
        print_abs(logo_x, cy+3, CLR_TITLE_ALT, "██╔═══╝ ██╔══██║██║           ██║╚██╔╝██║██╔══██║██║╚██╗██║");
        print_abs(logo_x, cy+4, CLR_TITLE,     "██║     ██║  ██║╚██████╗      ██║ ╚═╝ ██║██║  ██║██║ ╚████║");
        print_abs(logo_x, cy+5, CLR_TITLE,     "╚═╝     ╚═╝  ╚═╝ ╚═════╝      ╚═╝     ╚═╝╚═╝  ╚═╝╚═╝  ╚═══╝");

        /* Subtítulo */
        {
            const char *sub1 = "CONSOLE  EDITION   ·   ARCADE  CLASSIC";
            const char *sub2 = "UniCesumar  ·  Estruturas de Dados";
            print_abs(bx + (W - 38) / 2, cy + 7, CLR_SUBTITLE, sub1);
            print_abs(bx + (W - 34) / 2, cy + 8, CLR_DIM,      sub2);
        }

        /* Tabela de pontuação */
        int sy = by + 15;
        print_abs(bx + (W - 46) / 2, sy, CLR_DIM,
                  "─────────────  PONTUAÇÃO  ─────────────");

        int px = bx + 8;
        print_abs(px,      sy+1, CLR_PELLET, "·");
        print_abs(px + 3,  sy+1, CLR_DIM,    "10 PTS");
        print_abs(px,      sy+2, CLR_POWER,  "●");
        print_abs(px + 3,  sy+2, CLR_DIM,    "50 PTS");

        print_abs(px + 18, sy+1, CLR_BLINKY, "ᗣ");
        print_abs(px + 21, sy+1, CLR_DIM,    "200 PTS");
        print_abs(px + 18, sy+2, CLR_PINKY,  "ᗣ");
        print_abs(px + 21, sy+2, CLR_DIM,    "400 PTS");

        print_abs(px + 38, sy+1, CLR_INKY,   "ᗣ");
        print_abs(px + 41, sy+1, CLR_DIM,    "800 PTS");
        print_abs(px + 38, sy+2, CLR_CLYDE,  "ᗣ");
        print_abs(px + 41, sy+2, CLR_DIM,    "1600 PTS");
    }

    /* Atract mode: Pac-Man perseguido por fantasmas */
    int aw = W - 12;
    int total = aw + 12;
    int t = m->frame_count % total;
    int ay = by + H - 5;

    move_cursor(bx + 4, ay);
    for (int i = 0; i < W - 8; i++) printf(" ");

    int pac_x  = bx + 4 + t;
    int blinky = bx + 4 + t - 3;
    int pinky  = bx + 4 + t - 5;
    int inky   = bx + 4 + t - 7;
    int clyde  = bx + 4 + t - 9;

    int pellet_x = bx + 4 + ((t + aw/2) % total);
    if (pellet_x < bx + W - 4 && pellet_x > bx + 4) {
        move_cursor(pellet_x, ay);
        printf("%s ●%s", CLR_POWER, CLR_RESET);
    }

    if (clyde  > bx + 4 && clyde  < bx + W - 4) { move_cursor(clyde,  ay); printf("%sᗣ %s", CLR_CLYDE,  CLR_RESET); }
    if (inky   > bx + 4 && inky   < bx + W - 4) { move_cursor(inky,   ay); printf("%sᗣ %s", CLR_INKY,   CLR_RESET); }
    if (pinky  > bx + 4 && pinky  < bx + W - 4) { move_cursor(pinky,  ay); printf("%sᗣ %s", CLR_PINKY,  CLR_RESET); }
    if (blinky > bx + 4 && blinky < bx + W - 4) { move_cursor(blinky, ay); printf("%sᗣ %s", CLR_BLINKY, CLR_RESET); }
    if (pac_x  > bx + 4 && pac_x  < bx + W - 4) {
        const char *sp = ((m->frame_count / 3) % 2) ? "ᗧ " : "● ";
        move_cursor(pac_x, ay); printf("%s%s%s", CLR_PACMAN, sp, CLR_RESET);
    }

    /* "PRESSIONE ENTER" piscando */
    int blink = (m->frame_count / 10) % 2;
    int press_y = by + H - 3;
    move_cursor(bx + 4, press_y);
    for (int i = 0; i < W - 8; i++) printf(" ");
    if (blink) {
        const char *msg = "▶  PRESSIONE  ENTER  PARA  COMECAR  ◀";
        move_cursor(bx + (W - 37) / 2, press_y);
        printf("%s%s%s", CLR_TITLE, msg, CLR_RESET);
    }

    view_flush();
    m->frame_count++;
}

/* ======================== MENU PRINCIPAL (com seletor de mapas) ======================== */

static void menu_item_styled(int x, int y, int selected, const char *text, const char *hotkey, int width) {
    move_cursor(x, y);
    if (selected) {
        printf("%s%s ▶ %s%-*s   %s%s%s",
               CLR_SEL_BG, CLR_TITLE,
               CLR_TITLE, width, text,
               CLR_DIM, hotkey ? hotkey : "",
               CLR_RESET);
    } else {
        printf("   %s%-*s%s   %s%s%s",
               CLR_SUBTITLE, width, text, CLR_RESET,
               CLR_DIM2, hotkey ? hotkey : "",
               CLR_RESET);
    }
}

/* ======================== MENU PRINCIPAL — ESTILO ANOS 90 ======================== */

void view_draw_menu(GameModel *m) {
    static int last_sel   = -99;
    static int last_blink = -1;
    static int last_anim  = -1;
    static int last_score = -1;
    static int initialized = 0;

    /* Paleta retrô anos 90 */
    const char *C_BORDER  = "\033[38;5;46;1m";   /* verde neon */
    const char *C_TITLE1  = "\033[38;5;226;1m";  /* amarelo arcade */
    const char *C_TITLE2  = "\033[38;5;208;1m";  /* laranja */
    const char *C_SEL     = "\033[38;5;226;1m";  /* item selecionado: amarelo */
    const char *C_NORM    = "\033[38;5;252m";     /* item normal: cinza claro */
    const char *C_GHOST   = "\033[38;5;51;1m";   /* ciano */
    const char *C_DIM     = "\033[38;5;240m";     /* escuro */
    const char *C_BLINK   = "\033[38;5;196;1m";  /* vermelho piscante */
    const char *C_SCORE   = "\033[38;5;118;1m";  /* verde score */
    const char *C_PIXEL   = "\033[38;5;33;1m";   /* azul pixelado */

    /* Layout: 60 colunas x 36 linhas, começa em col 10, row 1 */
    int bx = 10, by = 1;
    int bw = 62, bh = 36;

    if (!initialized) {
        view_clear();
        initialized = 1;

        /* ── Borda pixelada estilo anos 90 ── */
        /* Topo */
        move_cursor(bx, by);
        printf("%s", C_BORDER);
        printf("╔");
        for (int i = 0; i < bw - 2; i++) printf((i % 2 == 0) ? "═" : "═");
        printf("╗%s", CLR_RESET);
        /* Laterais */
        for (int r = 1; r < bh - 1; r++) {
            move_cursor(bx,          by + r); printf("%s║%s", C_BORDER, CLR_RESET);
            move_cursor(bx + bw - 1, by + r); printf("%s║%s", C_BORDER, CLR_RESET);
        }
        /* Base */
        move_cursor(bx, by + bh - 1);
        printf("%s╚", C_BORDER);
        for (int i = 0; i < bw - 2; i++) printf("═");
        printf("╝%s", CLR_RESET);

        /* Fileira de pixels decorativos no topo (estilo gabinete arcade) */
        move_cursor(bx + 1, by + 1);
        printf("%s", C_PIXEL);
        for (int i = 0; i < bw - 2; i++)
            printf("%s", (i % 4 < 2) ? "▓" : "░");
        printf("%s", CLR_RESET);

        move_cursor(bx + 1, by + bh - 2);
        printf("%s", C_PIXEL);
        for (int i = 0; i < bw - 2; i++)
            printf("%s", (i % 4 < 2) ? "▓" : "░");
        printf("%s", CLR_RESET);

        /* ── Logo PAC-MAN estilo pixel art anos 90 ── */
        int ly = by + 3;
        int lx = bx + 5;
        /*
         *  PAC-MAN  — fonte ASCII de bloco, 4 linhas, ~54 colunas
         *  Testada caractere a caractere para soletrar corretamente.
         */
        print_abs(lx, ly,   C_TITLE1, " ____  __    ___       _  _   __    __ _");
        print_abs(lx, ly+1, C_TITLE1, "(  _ \\/__\\  / __)___  ( \\/ ) /__\\  (  ( \\");
        print_abs(lx, ly+2, C_TITLE2, " )___/(  )( ( (_(___) / \\/ \\(  )( _ )  (");
        print_abs(lx, ly+3, C_TITLE2, "(__) \\__)(__)\\___)    \\_)(_/ \\__/(_)\\__)");

        /* Sublinha do título */
        move_cursor(lx, ly + 5);
        printf("%s", C_DIM);
        for (int i = 0; i < bw - 8; i++) printf("·");
        printf("%s", CLR_RESET);

        /* Fantasmas estáticos decorativos */
        print_abs(bx + 3,      ly + 1, CLR_BLINKY, "ᗣ");
        print_abs(bx + bw - 4, ly + 1, CLR_PINKY,  "ᗣ");
        print_abs(bx + 3,      ly + 3, CLR_INKY,   "ᗣ");
        print_abs(bx + bw - 4, ly + 3, CLR_CLYDE,  "ᗣ");

        /* Tabela de pontuação — estilo PONTUAÇÕES DOS ANOS 90 */
        int py = by + 11;
        move_cursor(bx + 1, py);
        printf("%s", C_DIM);
        for (int i = 0; i < bw - 2; i++) printf("─");
        printf("%s", CLR_RESET);

        print_abs(bx + (bw/2) - 9, py + 1, C_GHOST, "* TABELA DE PONTOS *");
        int tx = bx + 5;
        print_abs(tx,      py+2, CLR_PELLET,  "· PILULA          10 PTS");
        print_abs(tx,      py+3, CLR_POWER,   "● POWER PELLET    50 PTS");
        print_abs(tx + 30, py+2, CLR_BLINKY,  "ᗣ FANTASMA x1    200 PTS");
        print_abs(tx + 30, py+3, CLR_PINKY,   "ᗣ FANTASMA x2    400 PTS");
        print_abs(tx,      py+4, "\033[38;5;226;1m", "» SPEED           150 PTS");
        print_abs(tx,      py+5, "\033[38;5;51;1m",  "◈ SHIELD          200 PTS");
        print_abs(tx + 30, py+4, "\033[38;5;159;1m", "❄ FREEZE          250 PTS");
        print_abs(tx + 30, py+5, "\033[38;5;213;1m", "⊕ MAGNET          300 PTS");

        move_cursor(bx + 1, py + 6);
        printf("%s", C_DIM);
        for (int i = 0; i < bw - 2; i++) printf("─");
        printf("%s", CLR_RESET);

        /* Rótulos fixos do menu */
        int my = by + 19;
        print_abs(bx + (bw/2) - 7, my - 1, C_GHOST, ">> SELECIONE <<");
    }

    /* ── HI-SCORE (atualiza se mudou) ── */
    if (m->high_score != last_score || !initialized) {
        last_score = m->high_score;
        move_cursor(bx + 2, by + 2);
        printf("%s 1UP%s  %s%06d%s    %sHI-SCORE%s  %s%06d%s",
               C_SCORE, CLR_RESET,
               C_TITLE1, m->score,    CLR_RESET,
               C_SCORE,  CLR_RESET,
               C_TITLE1, m->high_score, CLR_RESET);
    }

    /* ── Animação attract (Pac-Man fugindo dos fantasmas) ── */
    {
        int ay = by + 9;
        int ax = bx + 2;
        int w  = bw - 4;
        int total = w + 12;
        int t = (m->frame_count / 2) % total;

        if (t != last_anim) {
            last_anim = t;
            move_cursor(ax, ay);
            for (int i = 0; i < w; i++) printf(" ");

            /* Trilha de pellets */
            for (int i = 2; i < w - 2; i += 4) {
                move_cursor(ax + i, ay);
                printf("%s·%s", CLR_PELLET, CLR_RESET);
            }

            int pac = ax + (w - 1 - t);
            int b   = pac + 3, p = pac + 5, ink = pac + 7, c = pac + 9;

            if (pac > ax && pac < ax + w) {
                const char *sp = ((m->frame_count / 3) % 2) ? "ᗤ " : "● ";
                move_cursor(pac, ay);
                printf("%s%s%s", CLR_PACMAN, sp, CLR_RESET);
            }
            if (b > ax && b < ax + w)   { move_cursor(b,   ay); printf("%sᗣ %s", CLR_BLINKY, CLR_RESET); }
            if (p > ax && p < ax + w)   { move_cursor(p,   ay); printf("%sᗣ %s", CLR_PINKY,  CLR_RESET); }
            if (ink > ax && ink < ax+w) { move_cursor(ink, ay); printf("%sᗣ %s", CLR_INKY,   CLR_RESET); }
            if (c > ax && c < ax + w)   { move_cursor(c,   ay); printf("%sᗣ %s", CLR_CLYDE,  CLR_RESET); }
        }
    }

    /* ── Itens do menu (redesenha só quando seleção muda) ── */
    if (m->menu_selected != last_sel) {
        last_sel = m->menu_selected;
        int my = by + 19;
        int mx = bx + 12;

        const char *items[] = {
            "JOGAR",
            "AUTO-PLAY  (IA)",
            "HIGH SCORES",
            "AJUDA",
            "SAIR"
        };
        const char *keys[] = { "ENTER", "A", "H", "E", "Q" };
        int n = 5;

        for (int i = 0; i < n; i++) {
            move_cursor(bx + 2, my + i);
            for (int j = 0; j < bw - 4; j++) printf(" "); /* limpa linha */

            move_cursor(mx - 4, my + i);
            if (m->menu_selected == i) {
                printf("%s►%s ", C_SEL, CLR_RESET);
                printf("%s[ %s ]%s", C_SEL, items[i], CLR_RESET);
                /* Tecla de atalho à direita */
                move_cursor(bx + bw - 10, my + i);
                printf("%s[%s]%s", C_DIM, keys[i], CLR_RESET);
            } else {
                printf("  ");
                printf("%s  %s  %s", C_NORM, items[i], CLR_RESET);
                move_cursor(bx + bw - 10, my + i);
                printf("%s[%s]%s", C_DIM, keys[i], CLR_RESET);
            }
        }

        /* Mapa selecionado */
        int map_y = my + n + 1;
        move_cursor(bx + 2, map_y);
        for (int j = 0; j < bw - 4; j++) printf(" ");
        move_cursor(bx + 6, map_y);
        printf("%sMAPAː%s %s%-16s%s %s◄ M ►%s",
               C_DIM, CLR_RESET,
               C_GHOST, model_map_name(m->map_selected), CLR_RESET,
               C_DIM, CLR_RESET);
    }

    /* ── INSERT COIN piscando (estilo anos 90) ── */
    {
        int blink = (m->frame_count / 18) % 2;
        if (blink != last_blink) {
            last_blink = blink;
            int coin_y = by + bh - 3;
            move_cursor(bx + 1, coin_y);
            for (int i = 0; i < bw - 2; i++) printf(" ");
            if (blink) {
                int cx2 = bx + (bw - 26) / 2;
                move_cursor(cx2, coin_y);
                printf("%s** INSERT COIN TO CONTINUE **%s", C_BLINK, CLR_RESET);
            } else {
                int cx2 = bx + (bw - 30) / 2;
                move_cursor(cx2, coin_y);
                printf("%s   CREDITOS: 99   (C) 1992-2026   %s", C_DIM, CLR_RESET);
            }
        }
    }

    view_flush();
    m->frame_count++;
}




/* ======================== GAME OVER ======================== */

void view_draw_gameover(GameModel *m) {
    view_clear();
    
    int W = 50, H = 13;
    int cx = OFFSET_X + (MAP_W * CELL_W - W) / 2;
    int cy = OFFSET_Y + (MAP_H - H) / 2;

    draw_box_shadow(cx, cy, W, H);

    int tx = cx + 6;
    int ty = cy + 2;
    print_abs(tx + 0, ty,   CLR_GAMEOVER, " ██████   █████  ███    ███ ███████");
    print_abs(tx + 0, ty+1, CLR_GAMEOVER, "██       ██   ██ ████  ████ ██     ");
    print_abs(tx + 0, ty+2, CLR_GAMEOVER, "██   ███ ███████ ██ ████ ██ █████  ");
    print_abs(tx + 0, ty+3, CLR_GAMEOVER, "██    ██ ██   ██ ██  ██  ██ ██     ");
    print_abs(tx + 0, ty+4, CLR_GAMEOVER, " ██████  ██   ██ ██      ██ ███████");
    print_abs(tx + 12, ty+5, CLR_GAMEOVER, "OVER");

    move_cursor(cx + 4, cy + H - 4);
    printf("%sSCORE FINAL%s    %s%6d%s", CLR_DIM, CLR_RESET, CLR_SCORE, m->score, CLR_RESET);
    move_cursor(cx + 28, cy + H - 4);
    printf("%sHI-SCORE%s    %s%6d%s", CLR_DIM, CLR_RESET, CLR_TITLE, m->high_score, CLR_RESET);

    move_cursor(cx + 4, cy + H - 3);
    printf("%sENTER%s menu  ·  %sH%s scores  ·  %sQ%s sair",
           CLR_CYAN, CLR_DIM, CLR_CYAN, CLR_DIM, CLR_CYAN, CLR_DIM);

    view_flush();
}

/* ======================== VITORIA ======================== */

void view_draw_win(GameModel *m) {
    /* Flash dramático nas paredes */
    const char *flash_colors[] = {
        CLR_TITLE, CLR_TITLE_ALT, CLR_GREEN, CLR_CYAN, CLR_MAGENTA, CLR_TITLE
    };
    for (int f = 0; f < 12; f++) {
        const char *clr = flash_colors[f % 6];
        for (int y = 0; y < MAP_H; y++)
            for (int x = 0; x < MAP_W; x++)
                if (m->grid[y][x] == TILE_WALL) {
                    const char *g = wall_glyph(m, x, y);
                    move_cursor(OFFSET_X + x * CELL_W, OFFSET_Y + y);
                    printf("%s%s%s", clr, g, CLR_RESET);
                }
        view_flush();
        sleep_ms(120);
    }

    int W = 56, H = 18;
    int cx = OFFSET_X + (MAP_W * CELL_W - W) / 2;
    int cy = OFFSET_Y + (MAP_H - H) / 2;
    draw_box_shadow(cx, cy, W, H);

    print_abs(cx + 12, cy + 2, CLR_WIN_CLR, "★  L A B I R I N T O   C O M P L E T O  ★");

    move_cursor(cx + 4, cy + 4);
    printf("%sSCORE FINAL%s   %s%d%s    %sNIVEL%s   %s%d%s",
           CLR_DIM, CLR_RESET, CLR_TITLE, m->score, CLR_RESET,
           CLR_DIM, CLR_RESET, CLR_CYAN, m->level, CLR_RESET);

    /* Benchmark de sorting */
    move_cursor(cx + 4, cy + 6);
    printf("%sBENCHMARK DE ORDENAÇÃO  (μs)%s", CLR_GREEN, CLR_RESET);

    const char *sort_names[7] = {"Bubble","Selection","Insertion","Shell","Merge","Quick","Heap"};

    long long max_t = 1;
    for (int i = 0; i < 7; i++)
        if (m->sort_times[i] > max_t) max_t = m->sort_times[i];

    for (int i = 0; i < 7; i++) {
        int rr = cy + 7 + i;
        move_cursor(cx + 4, rr);
        printf("%s%-10s%s ", CLR_CYAN, sort_names[i], CLR_RESET);

        int bw = 26;
        int filled = (int)((m->sort_times[i] * bw) / max_t);
        if (filled < 1 && m->sort_times[i] > 0) filled = 1;
        if (filled > bw) filled = bw;
        printf("%s", CLR_TITLE_ALT);
        for (int j = 0; j < filled; j++)       printf("█");
        printf("%s", CLR_DIM2);
        for (int j = filled; j < bw; j++)      printf("░");
        printf("%s  %s%6lld%s μs",
               CLR_RESET, CLR_SCORE, m->sort_times[i], CLR_RESET);
    }

    move_cursor(cx + 4, cy + H - 2);
    printf("%sPressione ENTER para continuar%s", CLR_DIM, CLR_RESET);

    view_flush();
}

/* ======================== HIGH SCORES (com pódio) ======================== */

void view_draw_scores(GameModel *m) {
    view_clear();

    int W = 64, H = 34;
    int cx = 6, cy = 1;
    draw_box_shadow(cx, cy, W, H);

    print_abs(cx + 16, cy + 2, CLR_TITLE,
              "★  H I G H   S C O R E S  ★");
    print_abs(cx + 18, cy + 3, CLR_DIM,
              "BST + Quick Sort em tempo real");

    int scores[20];
    char names[20][16];
    int count = 0;
    bst_inorder_rev(m->score_tree, scores, names, &count, 10);

    int sorted[20];
    memcpy(sorted, scores, count * sizeof(int));
    if (count > 1) quick_sort(sorted, 0, count - 1);

    /* ── Pódio para top 3 ── */
    int podium_y = cy + 5;
    int col2 = cx + 8;
    int col1 = cx + 24;
    int col3 = cx + 44;

    if (count >= 2) {
        char buf[48];
        snprintf(buf, sizeof(buf), " %-7s ", names[1]);
        print_abs(col2, podium_y,     CLR_SUBTITLE, buf);
        snprintf(buf, sizeof(buf), " %5d ", scores[1]);
        print_abs(col2, podium_y + 1, CLR_CYAN, buf);
    }
    if (count >= 1) {
        char buf[48];
        snprintf(buf, sizeof(buf), "  ★ %-5s ★", names[0]);
        print_abs(col1, podium_y - 1, CLR_TITLE, buf);
        snprintf(buf, sizeof(buf), "    %6d  ", scores[0]);
        print_abs(col1, podium_y,     CLR_TITLE, buf);
    }
    if (count >= 3) {
        char buf[48];
        snprintf(buf, sizeof(buf), " %-7s ", names[2]);
        print_abs(col3, podium_y + 2, CLR_SUBTITLE, buf);
        snprintf(buf, sizeof(buf), " %5d ", scores[2]);
        print_abs(col3, podium_y + 3, CLR_ORANGE, buf);
    }

    /* Blocos do pódio */
    if (count >= 2) {
        print_abs(col2, podium_y + 2, CLR_CYAN, " ┌─────┐ ");
        print_abs(col2, podium_y + 3, CLR_CYAN, " │  2  │ ");
        print_abs(col2, podium_y + 4, CLR_CYAN, " │     │ ");
        print_abs(col2, podium_y + 5, CLR_CYAN, " └─────┘ ");
    }
    if (count >= 1) {
        print_abs(col1, podium_y + 1, CLR_TITLE, "  ┌─────┐  ");
        print_abs(col1, podium_y + 2, CLR_TITLE, "  │  1  │  ");
        print_abs(col1, podium_y + 3, CLR_TITLE, "  │     │  ");
        print_abs(col1, podium_y + 4, CLR_TITLE, "  │     │  ");
        print_abs(col1, podium_y + 5, CLR_TITLE, "  └─────┘  ");
    }
    if (count >= 3) {
        print_abs(col3, podium_y + 4, CLR_ORANGE, " ┌─────┐ ");
        print_abs(col3, podium_y + 5, CLR_ORANGE, " └─────┘ ");
    }

    /* ── Tabela 4-10 ── */
    int ty = cy + 15;
    move_cursor(cx + 4, ty);
    printf("%s  POS   NOME           PONTOS      GRADE%s", CLR_DIM, CLR_RESET);
    move_cursor(cx + 4, ty + 1);
    printf("%s──────────────────────────────────────────%s", CLR_DIM2, CLR_RESET);

    const char *grades[] = {"S+","S","A+","A","B+","B","C+","C","D","F"};
    const char *gclr[] = {
        CLR_TITLE, CLR_TITLE, CLR_GREEN, CLR_GREEN,
        CLR_CYAN, CLR_CYAN, CLR_MAGENTA, CLR_MAGENTA,
        CLR_ORANGE, CLR_GAMEOVER
    };

    for (int i = 3; i < 10; i++) {
        move_cursor(cx + 4, ty + 2 + (i - 3));
        if (i < count) {
            printf("  %s%2d.%s   %s%-10s%s   %s%7d%s pts    %s%2s%s",
                   CLR_DIM, i + 1, CLR_RESET,
                   CLR_SUBTITLE, names[i], CLR_RESET,
                   CLR_SCORE, scores[i], CLR_RESET,
                   gclr[i], grades[i], CLR_RESET);
        } else {
            printf("  %s%2d.   ---           -------         -%s",
                   CLR_DIM2, i + 1, CLR_RESET);
        }
    }

    /* Info estruturas */
    move_cursor(cx + 4, cy + H - 5);
    printf("%sBST%s h=%-2d n=%-2d   %sAVL%s h=%-2d b=%-2d   %sSort%s QuickSort O(n log n)",
           CLR_CYAN, CLR_RESET,
           bst_height(m->score_tree), bst_count(m->score_tree),
           CLR_CYAN, CLR_RESET,
           avl_height(m->powerup_tree), avl_balance_factor(m->powerup_tree),
           CLR_CYAN, CLR_RESET);

    move_cursor(cx + 4, cy + H - 3);
    printf("%sENTER para voltar ao menu%s", CLR_DIM, CLR_RESET);

    view_flush();
}

/* ======================== MODO EXPLICAÇÃO ======================== */

void view_draw_help(GameModel *m) {
    (void)m;
    view_clear();

    int W = 68, H = 34;
    int bx = 4, by = 2;
    draw_box_shadow(bx, by, W, H);

    print_abs(bx + 22, by + 2, CLR_TITLE, "★  M O D O   E X P L I C A C A O  ★");
    print_abs(bx + 18, by + 3, CLR_DIM,   "Como ganhar + estruturas por trás do jogo");

    int r = by + 5;

    move_cursor(bx + 3, r++); printf("%s● OBJETIVO%s", CLR_GREEN, CLR_RESET);
    move_cursor(bx + 5, r++); printf("%sColete todos os pontos do labirinto sem ser pego.%s", CLR_SUBTITLE, CLR_RESET);
    move_cursor(bx + 5, r++); printf("%sZerou os pontos → próximo nível.%s", CLR_SUBTITLE, CLR_RESET);
    r++;

    move_cursor(bx + 3, r++); printf("%s● POWER PELLET  %s ●  %s(50 pts)%s",
                                     CLR_GREEN, CLR_POWER, CLR_DIM, CLR_RESET);
    move_cursor(bx + 5, r++); printf("%sFantasmas viram azuis e podem ser comidos por:%s", CLR_SUBTITLE, CLR_RESET);
    move_cursor(bx + 5, r++); printf("  %s200 → 400 → 800 → 1600 pts%s (combo dobra a cada um)",
                                     CLR_ORANGE, CLR_RESET);
    r++;

    move_cursor(bx + 3, r++); printf("%s● FANTASMAS E SUAS IA%s", CLR_GREEN, CLR_RESET);
    move_cursor(bx + 5, r++); printf("%sᗣ%s %sBlinky%s vermelho: %sDijkstra%s (caminho mínimo)",
                                     CLR_BLINKY, CLR_RESET, CLR_BLINKY, CLR_RESET, CLR_CYAN, CLR_RESET);
    move_cursor(bx + 5, r++); printf("%sᗣ%s %sPinky%s  rosa:     %sBFS%s (largura, antecipa Pac-Man)",
                                     CLR_PINKY, CLR_RESET, CLR_PINKY, CLR_RESET, CLR_CYAN, CLR_RESET);
    move_cursor(bx + 5, r++); printf("%sᗣ%s %sInky%s   ciano:    %sDFS%s (profundidade, imprevisível)",
                                     CLR_INKY, CLR_RESET, CLR_INKY, CLR_RESET, CLR_CYAN, CLR_RESET);
    move_cursor(bx + 5, r++); printf("%sᗣ%s %sClyde%s  laranja:  %sManhattan%s (distância simples)",
                                     CLR_CLYDE, CLR_RESET, CLR_CLYDE, CLR_RESET, CLR_CYAN, CLR_RESET);
    r++;

    move_cursor(bx + 3, r++); printf("%s● CONTROLES%s", CLR_GREEN, CLR_RESET);
    move_cursor(bx + 5, r++); printf("%sW A S D%s ou %s← ↑ ↓ →%s   mover Pac-Man",
                                     CLR_CYAN, CLR_RESET, CLR_CYAN, CLR_RESET);
    move_cursor(bx + 5, r++); printf("%sP%s pausa    %sQ%s sair    %sH%s scores",
                                     CLR_CYAN, CLR_RESET, CLR_CYAN, CLR_RESET, CLR_CYAN, CLR_RESET);
    r++;

    move_cursor(bx + 3, r++); printf("%s● AUTO-PLAY%s", CLR_GREEN, CLR_RESET);
    move_cursor(bx + 5, r++); printf("%sSimulated Annealing planeja vários passos à frente.%s",
                                     CLR_SUBTITLE, CLR_RESET);
    move_cursor(bx + 5, r++); printf("%sNo power, muda para HUNT e prioriza fantasmas vulneráveis.%s",
                                     CLR_SUBTITLE, CLR_RESET);

    move_cursor(bx + 3, by + H - 3);
    printf("%sENTER / Esc — voltar ao menu%s", CLR_DIM, CLR_RESET);

    view_flush();
}
