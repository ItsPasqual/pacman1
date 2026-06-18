/*
 * ============================================================
 *  PAC-MAN Console — Projeto MVC em C  [VERSAO APRIMORADA]
 * ============================================================
 *  Estruturas de dados academicas integradas ao gameplay:
 *
 *  - Arvore Binaria de Busca (BST)  → ranking de high scores
 *  - Arvore AVL (balanceada)        → inventario de power-ups
 *  - Grafos (matriz + lista adj.)   → representacao do labirinto
 *  - Busca em profundidade (DFS)    → IA do fantasma Inky
 *  - Busca em largura (BFS)         → IA do fantasma Pinky + Auto-Play
 *  - Dijkstra                       → IA do fantasma Blinky
 *  - Bubble/Selection/Insertion/Shell/Merge/Quick/Heap Sort → rankings
 * ============================================================
 */

#ifndef PACMAN_H
#define PACMAN_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#include <conio.h>
#include <windows.h>
#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif
#else
#include <unistd.h>
#include <termios.h>
#include <fcntl.h>
#endif

/* ======================== CONSTANTES ======================== */

#define MAP_W       28
#define MAP_H       31
#define GHOSTS      4
#define FRAME_MS    95          /* mais lento = mais fácil */
#define POWER_TIME  220         /* power pellet dura quase o dobro */
#define START_LIVES 5           /* 5 vidas */
#define MAX_SCORES  100
#define CELL_W      2
#define OFFSET_X    2
#define OFFSET_Y    6
#define TUNNEL_ROW  14
#define INF         999999
#define MAP_COUNT   4

/* Poderes especiais — duração em frames */
#define SPEED_DURATION   480   /* ~45s */
#define SHIELD_DURATION  1     /* 1 morte absorvida */
#define MAGNET_RADIUS    4     /* cells */
#define FREEZE_DURATION  300   /* ~28s */

/* Frutas bônus */
#define FRUIT_NONE    0
#define FRUIT_CHERRY  1   /* 100 pts */
#define FRUIT_STRAWB  2   /* 300 pts */
#define FRUIT_ORANGE  3   /* 500 pts */
#define FRUIT_APPLE   4   /* 700 pts */
#define FRUIT_MELON   5   /* 1000 pts */
#define FRUIT_BELL    6   /* 3000 pts */
#define FRUIT_KEY     7   /* 5000 pts */

/* Modo Scatter: fantasmas fogem para cantos */
#define SCATTER_DURATION  120  /* frames */
#define SCATTER_INTERVAL  600  /* frames entre cada scatter */

/* Modo Frenezi: multiplicador temporario */
#define FRENZY_DURATION   180  /* frames */
#define FRENZY_THRESHOLD  2    /* power pellets em sequencia */

/* ======================== NOVOS PODERES NO MAPA ======================== */

#define TILE_PU_SPEED   6   /* Pac-Man move 2x por 8s   — ícone: ➤  */
#define TILE_PU_SHIELD  7   /* Escudo: absorve 1 morte   — ícone: ◈  */
#define TILE_PU_FREEZE  8   /* Congela fantasmas por 5s  — ícone: ❄  */
#define TILE_PU_MAGNET  9   /* Atrai pellets (+pts auto) — ícone: ⚡ */
#define TILE_PU_INVIS   10  /* Invisível: fantasmas ignoram Pac-Man por 6s — ícone: ◎ */

#define PU_SPEED_FRAMES   480   /* ~8 segundos  */
#define PU_FREEZE_FRAMES  300   /* ~5 segundos  */
#define PU_MAGNET_FRAMES  360   /* ~6 segundos  */
#define PU_INVIS_FRAMES   360   /* ~6 segundos  */

/* ======================== DIFICULDADE ======================== */

/* Modo mais fácil: fantasmas mais lentos + power_time maior */
#define GHOST_SLOW_FRAMES  2   /* move a cada N frames (normal) */
#define POWER_TIME_EASY    200 /* mais tempo de power */
#define RELEASE_DELAY_EASY 60  /* mais demora pra sair da ghost house */

/* ======================== CORES POR MAPA ======================== */

/* Mapa 0 — Clássico: azul arcade */
#define MAP0_WALL    "\033[38;5;33m"
#define MAP0_WALL_HI "\033[38;5;51m"
#define MAP0_PELLET  "\033[38;5;223m"

/* Mapa 1 — Arena: verde neon (estilo CRT verde) */
#define MAP1_WALL    "\033[38;5;46m"
#define MAP1_WALL_HI "\033[38;5;118m"
#define MAP1_PELLET  "\033[38;5;156m"

/* Mapa 2 — Labirinto: roxo/magenta retro */
#define MAP2_WALL    "\033[38;5;129m"
#define MAP2_WALL_HI "\033[38;5;201m"
#define MAP2_PELLET  "\033[38;5;219m"

/* Mapa 3 — Extra: laranja/vermelho quente */
#define MAP3_WALL    "\033[38;5;202m"
#define MAP3_WALL_HI "\033[38;5;214m"
#define MAP3_PELLET  "\033[38;5;229m"

/* ======================== PALETA DE CORES 256 (estilo arcade clássico) ======================== */

/* Paredes: roxo-magenta arcade (estilo gabinete japonês) */
#define CLR_WALL        "\033[38;5;93m"
#define CLR_WALL_DIM    "\033[38;5;55m"
#define CLR_WALL_HI     "\033[38;5;129m"
#define CLR_PELLET      "\033[38;5;223m"
#define CLR_POWER       "\033[38;5;221;1m"
#define CLR_DOOR        "\033[38;5;217m"

#define CLR_PACMAN      "\033[38;5;226;1m"
#define CLR_PACMAN_SHADOW "\033[38;5;220m"
#define CLR_BLINKY      "\033[38;5;196;1m"
#define CLR_PINKY       "\033[38;5;213;1m"
#define CLR_INKY        "\033[38;5;51;1m"
#define CLR_CLYDE       "\033[38;5;214;1m"
#define CLR_VULN        "\033[38;5;27;1m"
#define CLR_VULN2       "\033[38;5;231;1m"

#define CLR_TITLE       "\033[38;5;226;1m"
#define CLR_TITLE_ALT   "\033[38;5;208;1m"
#define CLR_SUBTITLE    "\033[38;5;229m"
#define CLR_SCORE       "\033[38;5;231;1m"
#define CLR_GREEN       "\033[38;5;118;1m"
#define CLR_CYAN        "\033[38;5;51m"
#define CLR_MAGENTA     "\033[38;5;213m"
#define CLR_ORANGE      "\033[38;5;214m"
#define CLR_DIM         "\033[38;5;243m"
#define CLR_DIM2        "\033[38;5;238m"
#define CLR_PANEL_BORDER "\033[38;5;240m"
#define CLR_PANEL_BORDER2 "\033[38;5;238m"
#define CLR_PANEL_HDR   "\033[38;5;75m"

#define CLR_READY       "\033[38;5;226;1m"
#define CLR_GAMEOVER    "\033[38;5;196;1m"
#define CLR_WIN_CLR     "\033[38;5;118;1m"
#define CLR_AUTO_TAG    "\033[38;5;118;1m"

#define CLR_HL_BG       "\033[48;5;234m"
#define CLR_SEL_BG      "\033[48;5;236m"
#define CLR_BG_DARK     "\033[48;5;232m"

#define CLR_RESET       "\033[0m"

/* ======================== ENUMS ======================== */

typedef enum {
    TILE_EMPTY = 0, TILE_WALL, TILE_PELLET, TILE_POWER, TILE_DOOR, TILE_TUNNEL,
    /* Poderes especiais do Pac-Man */
    TILE_SPEED,    /* bota de correr   — Pac-Man fica mais rápido por 8s */
    TILE_SHIELD,   /* escudo           — próxima morte é ignorada */
    TILE_MAGNET,   /* íman             — suga todos os pellets num raio de 4 */
    TILE_FREEZE,   /* relógio          — congela fantasmas por 6s */
    TILE_INVIS     /* fantasma-olho    — Pac-Man fica invisível por 6s */
} TileType;

typedef enum {
    STATE_MENU, STATE_PLAYING, STATE_PAUSED, STATE_DYING,
    STATE_WIN, STATE_GAMEOVER, STATE_SCORES, STATE_HELP, STATE_QUIT
} GameState;

/* ======================== ENTIDADES ======================== */

typedef struct { int x, y, dx, dy, start_x, start_y; } Entity;

typedef struct {
    Entity e;
    char symbol;
    int vulnerable, eaten, in_house, release_timer;
} Ghost;

/* ======================== ESTRUTURAS DE DADOS ======================== */

typedef struct BSTNode {
    int score; char name[16];
    struct BSTNode *left, *right;
} BSTNode;

typedef struct AVLNode {
    int key, value, height;
    struct AVLNode *left, *right;
} AVLNode;

typedef struct AdjNode {
    int vertex, weight;
    struct AdjNode *next;
} AdjNode;

typedef struct {
    int num_vertices;
    AdjNode **adj_list;
    int *adj_matrix;
    int matrix_allocated;
} Graph;

typedef struct QueueNode { int data; struct QueueNode *next; } QueueNode;
typedef struct { QueueNode *front, *rear; int size; } Queue;
typedef struct { int vertex, dist; } HeapItem;
typedef struct { HeapItem *items; int size, capacity; } MinHeap;

/* ======================== GAME MODEL ======================== */

typedef struct {
    int grid[MAP_H][MAP_W];
    int pellets_left, total_pellets;

    Entity pacman;
    Ghost  ghosts[GHOSTS];

    GameState state;
    int score, high_score, lives, level;
    int power_timer, ghost_eat_combo;
    int frame_count, ready_timer, death_anim;
    int running;

    int desired_dx, desired_dy;
    int current_dx, current_dy;

    BSTNode *score_tree;
    AVLNode *powerup_tree;
    Graph   *maze_graph;

    int dijkstra_dist[MAP_H * MAP_W];
    int dijkstra_prev[MAP_H * MAP_W];
    int bfs_dist[MAP_H * MAP_W];
    int bfs_prev[MAP_H * MAP_W];
    int dfs_path[MAP_H * MAP_W];
    int dfs_path_len;

    int score_history[MAX_SCORES];
    int score_history_count;

    /* Modo auto-play */
    int auto_play;
    int auto_update_counter;
    char auto_status[64];
    int auto_pellets_eaten;
    int auto_ghosts_eaten;

    /* Overlay de bônus (ex.: +200 ao comer fantasma) */
    int bonus_timer;   /* frames restantes */
    int bonus_points;
    int bonus_x, bonus_y; /* coordenadas no grid */

    /* ---- NOVIDADES ---- */

    /* Sistema de Frutas Bônus */
    int fruit_type;       /* FRUIT_* */
    int fruit_x, fruit_y; /* posição no grid */
    int fruit_timer;      /* frames até sumir (0 = sem fruta) */
    int fruit_spawn_counter; /* frames desde ultimo spawn */
    int fruits_eaten;        /* total de frutas coletadas nesta partida */

    /* Modo Frenezi (multiplicador após power pellets rápidos) */
    int frenzy_timer;        /* frames restantes de frenezi (0 = inativo) */
    int frenzy_multiplier;   /* x2, x3... */
    int power_streak;        /* power pellets comidos em sequência */
    int last_power_frame;    /* frame em que comeu o ultimo power pellet */

    /* Modo Scatter (fantasmas fogem para cantos) */
    int scatter_timer;       /* frames restantes de scatter */
    int scatter_cooldown;    /* frames até próximo scatter */
    int scatter_phase;       /* numero de scatters já ocorridos */

    /* Blinky "Cruise Elroy" — acelera conforme pellets somem */
    int elroy_active;        /* 1 se Blinky está no modo Elroy */
    int elroy_speed_counter; /* frame skip control */

    /* Estatísticas da partida */
    int stat_pellets_eaten;  /* total de pellets comidos */
    int stat_ghosts_eaten;   /* total de fantasmas comidos */
    int stat_deaths;         /* mortes nesta partida */
    int stat_power_used;     /* power pellets usados */
    int stat_frames;         /* tempo total em frames */

    /* Poderes especiais do Pac-Man */
    int speed_timer;         /* frames restantes de velocidade */
    int speed_step;          /* contador interno para double-step */
    int shield_active;       /* 1 = escudo ativo (absorve 1 morte) */
    int freeze_timer;        /* frames restantes de congelamento */
    int powerup_message_timer; /* frames para mostrar nome do power */
    char powerup_message[32];  /* "SPEED!", "SHIELD!" etc. */

    /* Posições anteriores para apagar rastro */
    int pac_prev_x, pac_prev_y;
    int ghost_prev_x[GHOSTS], ghost_prev_y[GHOSTS];

    /* ---- PODERES ESPECIAIS NO MAPA ---- */
    int pu_speed_timer;   /* frames restantes de velocidade dupla */
    int pu_freeze_timer;  /* frames restantes de congelamento */
    int pu_magnet_timer;  /* frames restantes de imã de pellets */
    int pu_shield;        /* 1 = escudo ativo (absorve 1 morte) */
    int pu_speed_step;    /* controle de frame skip p/ velocidade */
    int invis_timer;      /* frames restantes de invisibilidade */

    /* Tempos de sorting (em microsegundos) */
    long long sort_times[7]; /* bubble, selection, insertion, shell, merge, quick, heap */

    /* Buffer para algoritmos de busca */
    int search_visited[MAP_H * MAP_W];

    /* Menu */
    int menu_selected; /* 0..N-1 */
    int map_selected;  /* 0..MAP_COUNT-1 */

    /* Splash mostrado uma vez */
    int splash_shown;

} GameModel;

/* ======================== PROTOTIPOS — MODEL ======================== */

BSTNode *bst_insert(BSTNode *root, int score, const char *name);
BSTNode *bst_search(BSTNode *root, int score);
BSTNode *bst_remove(BSTNode *root, int score);
void     bst_inorder(BSTNode *root, int *arr, int *count, int max);
void     bst_inorder_rev(BSTNode *root, int *arr, char names[][16], int *count, int max);
BSTNode *bst_min(BSTNode *root);
BSTNode *bst_max(BSTNode *root);
int      bst_height(BSTNode *root);
int      bst_count(BSTNode *root);
void     bst_free(BSTNode *root);

AVLNode *avl_insert(AVLNode *root, int key, int value);
AVLNode *avl_remove(AVLNode *root, int key);
AVLNode *avl_search(AVLNode *root, int key);
int      avl_height(AVLNode *node);
AVLNode *avl_rotate_left(AVLNode *node);
AVLNode *avl_rotate_right(AVLNode *node);
AVLNode *avl_rotate_left_right(AVLNode *node);
AVLNode *avl_rotate_right_left(AVLNode *node);
int      avl_balance_factor(AVLNode *node);
void     avl_free(AVLNode *root);

Graph   *graph_create(int num_vertices);
void     graph_add_edge(Graph *g, int u, int v, int weight);
void     graph_build_from_map(Graph *g, int grid[MAP_H][MAP_W]);
void     graph_free(Graph *g);
int      graph_has_edge_matrix(Graph *g, int u, int v);
int      graph_has_edge_list(Graph *g, int u, int v);

void     bfs(Graph *g, int src, int *dist, int *prev);
void     dfs(Graph *g, int src, int dst, int *visited, int *path, int *path_len);
void     dijkstra(Graph *g, int src, int *dist, int *prev, int *visited);

void     bubble_sort(int *arr, int n);
void     selection_sort(int *arr, int n);
void     insertion_sort(int *arr, int n);
void     shell_sort(int *arr, int n);
void     merge_sort(int *arr, int n);
void     quick_sort(int *arr, int low, int high);
void     heap_sort(int *arr, int n);

MinHeap *heap_create(int capacity);
void     heap_push(MinHeap *h, int vertex, int dist);
HeapItem heap_pop(MinHeap *h);
int      heap_empty(MinHeap *h);
void     heap_free(MinHeap *h);

Queue   *queue_create(void);
void     queue_push(Queue *q, int data);
int      queue_pop(Queue *q);
int      queue_empty(Queue *q);
void     queue_free(Queue *q);

void     model_init(GameModel *m);
void     model_load_map(GameModel *m);
const char *model_map_name(int index);
void     model_reset_positions(GameModel *m);
void     model_move_pacman(GameModel *m);
void     model_move_ghosts(GameModel *m);
int      model_check_collisions(GameModel *m);
int      model_is_walkable(GameModel *m, int x, int y, int for_ghost);
void     model_free(GameModel *m);
int      model_coord_to_vertex(int x, int y);
void     model_vertex_to_coord(int v, int *x, int *y);
void     model_update_fruit(GameModel *m);
void     model_check_fruit(GameModel *m);
int      model_fruit_score(int type);
const char *model_fruit_symbol(int type);
const char *model_fruit_color(int type);
void     model_update_frenzy(GameModel *m);
void     model_update_scatter(GameModel *m);
void     model_update_elroy(GameModel *m);
void     model_apply_powerup(GameModel *m, int tile_type);
void     model_update_powerups(GameModel *m);
void     model_spawn_special_powers(GameModel *m);
void     model_update_powerups(GameModel *m);
void     model_spawn_map_powerups(GameModel *m);
const char *model_wall_color(int map_sel);
const char *model_wall_hi_color(int map_sel);
const char *model_pellet_color(int map_sel);

/* ======================== PROTOTIPOS — VIEW ======================== */

void  view_init(void);
void  view_cleanup(void);
void  view_clear(void);
void  view_draw_splash(GameModel *m);
void  view_draw_menu(GameModel *m);
void  view_draw_game(GameModel *m);
void  view_draw_map(GameModel *m);
void  view_draw_entities(GameModel *m);
void  view_erase_entities(GameModel *m);
void  view_draw_hud(GameModel *m);
void  view_draw_side_panel(GameModel *m);
void  view_draw_ready(void);
void  view_clear_ready(void);
void  view_draw_gameover(GameModel *m);
void  view_draw_win(GameModel *m);
void  view_draw_death_anim(GameModel *m, int frame);
void  view_draw_scores(GameModel *m);
void  view_draw_help(GameModel *m);
void  view_draw_cell(GameModel *m, int x, int y);
void  view_draw_bonus(GameModel *m);
void  view_draw_fruit(GameModel *m);
void  view_draw_frenzy_indicator(GameModel *m);
void  view_draw_scatter_indicator(GameModel *m);
void  view_draw_stats(GameModel *m);
void  view_draw_powerup_message(GameModel *m);
void  view_draw_powerup_hud(GameModel *m);
void  view_flush(void);

/* ======================== PROTOTIPOS — CONTROLLER ======================== */

void  controller_run(GameModel *m);
void  controller_handle_input(GameModel *m);
void  controller_update(GameModel *m);
void  controller_menu_input(GameModel *m);
void  controller_auto_play(GameModel *m);

/* ======================== UTILIDADES ======================== */

void  sleep_ms(int ms);
void  enable_ansi(void);
int   kbhit_custom(void);
int   getch_custom(void);
int   manhattan(int x1, int y1, int x2, int y2);

#endif /* PACMAN_H */
