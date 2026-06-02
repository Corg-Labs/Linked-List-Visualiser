/*
 * linked.c — Interactive Doubly-Linked List Visualiser
 * Corg-Labs | gcc linked.c -o linked
 *
 * Commands:
 *   push_front N      — prepend value N
 *   push_back  N      — append value N
 *   pop_front         — remove first element
 *   pop_back          — remove last element
 *   insert_at POS N   — insert N before index POS (0-based)
 *   delete_at POS     — remove node at index POS
 *   reverse           — reverse the list in-place
 *   find N            — highlight node with value N
 *   clear             — remove all nodes
 *   quit              — exit
 *
 * Display:  [HEAD] ⟺ [v0] ⟺ [v1] ⟺ … ⟺ [TAIL]
 * Most-recently-changed node is highlighted in green.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

/* ── ANSI colours ───────────────────────────────────────────────────────── */
#define RST    "\033[0m"
#define BOLD   "\033[1m"
#define DIM    "\033[2m"
#define CYAN   "\033[1;36m"
#define GREEN  "\033[1;32m"
#define YELLOW "\033[1;33m"
#define RED    "\033[1;31m"
#define BLUE   "\033[1;34m"

/* ── Node ───────────────────────────────────────────────────────────────── */
typedef struct Node {
    int          val;
    int          id;        /* monotonically-increasing insertion ID        */
    struct Node *prev, *next;
} Node;

static Node *head     = NULL;
static Node *tail     = NULL;
static int   length   = 0;
static int   next_id  = 0;
static int   hot_id   = -1;   /* id of the most-recently changed node       */
static int   find_val = -999999; /* value highlighted by 'find'             */

/* ── Helpers ────────────────────────────────────────────────────────────── */
static Node *mknode(int v) {
    Node *n = calloc(1, sizeof *n);
    if (!n) { perror("calloc"); exit(1); }
    n->val = v;
    n->id  = next_id++;
    return n;
}

/* unlink and free a node, updating head/tail/length */
static void unlink(Node *n) {
    if (n->prev) n->prev->next = n->next;
    else         head = n->next;
    if (n->next) n->next->prev = n->prev;
    else         tail = n->prev;
    length--;
    free(n);
}

/* insert node `n` before node `ref` (NULL ref ⟹ append) */
static void insert_before(Node *n, Node *ref) {
    if (!ref) {                         /* append at tail */
        n->prev = tail;
        n->next = NULL;
        if (tail) tail->next = n; else head = n;
        tail = n;
    } else {
        n->prev = ref->prev;
        n->next = ref;
        if (ref->prev) ref->prev->next = n; else head = n;
        ref->prev = n;
    }
    length++;
}

/* return node at 0-based index, or NULL */
static Node *node_at(int pos) {
    if (pos < 0 || pos >= length) return NULL;
    Node *cur = head;
    for (int i = 0; i < pos; i++) cur = cur->next;
    return cur;
}

/* ── List operations ────────────────────────────────────────────────────── */
static void push_front(int v) {
    Node *n = mknode(v);
    insert_before(n, head);
    hot_id = n->id;
}

static void push_back(int v) {
    Node *n = mknode(v);
    insert_before(n, NULL);
    hot_id = n->id;
}

static int pop_front(void) {
    if (!head) return 0;
    hot_id = -1;
    unlink(head);
    return 1;
}

static int pop_back(void) {
    if (!tail) return 0;
    hot_id = -1;
    unlink(tail);
    return 1;
}

static int insert_at(int pos, int v) {
    if (pos < 0 || pos > length) return 0;
    Node *ref = (pos == length) ? NULL : node_at(pos);
    Node *n   = mknode(v);
    insert_before(n, ref);
    hot_id = n->id;
    return 1;
}

static int delete_at(int pos) {
    Node *n = node_at(pos);
    if (!n) return 0;
    hot_id = -1;
    unlink(n);
    return 1;
}

static void reverse(void) {
    Node *cur = head;
    tail = head;
    while (cur) {
        Node *tmp   = cur->next;
        cur->next   = cur->prev;
        cur->prev   = tmp;
        if (!tmp) head = cur;
        cur = tmp;
    }
    hot_id = -1;
}

static void clear_list(void) {
    Node *cur = head;
    while (cur) { Node *nx = cur->next; free(cur); cur = nx; }
    head = tail = NULL;
    length = 0;
    hot_id = -1;
    find_val = -999999;
}

/* ── Visualiser ─────────────────────────────────────────────────────────── *
 *
 * Prints the list horizontally.  When the list is wide, it wraps onto
 * continuation lines with a visual indent.
 *
 * ┌──────┐     ┌─────┐     ┌─────┐
 * │ HEAD │ ⟺  │  3  │ ⟺  │  7  │ …
 * └──────┘     └─────┘     └─────┘
 * ─────────────────────────────────────────────────────────────────────── */


static void draw_list(void) {
    printf("\n");

    if (!head) {
        printf(DIM "  (list is empty)\n" RST);
        printf("\n  " BOLD "Length: " RST "0\n\n");
        return;
    }

    /* Build arrays of top/mid/bot strings per slot */
    /* Max nodes we'll draw: if list is huge, we abbreviate */
    const int MAX_DRAW = 20;

    typedef struct { char top[64]; char mid[128]; char bot[64]; int w; } Cell;

    /* Count slots: HEAD sentinel + nodes (up to MAX_DRAW) + maybe "…" + TAIL */
    int draw_count = (length <= MAX_DRAW) ? length : MAX_DRAW;
    int total_cells = 1 + draw_count + (length > MAX_DRAW ? 1 : 0) + 1;

    Cell *cells = calloc(total_cells, sizeof *cells);
    if (!cells) { perror("calloc"); return; }

    int ci = 0;

    /* HEAD sentinel: reuse cell_lines with is_sentinel flag */
    /* We pass fake pointers to distinguish HEAD vs TAIL */
    {
        /* manually build HEAD cell */
        const char *col = BLUE;
        snprintf(cells[ci].top, 64, "%s┌──────┐" RST, col);
        snprintf(cells[ci].mid, 128, "%s│" BOLD " HEAD " "%s│" RST, col, col);
        snprintf(cells[ci].bot, 64, "%s└──────┘" RST, col);
        cells[ci].w = 8;
        ci++;
    }

    Node *cur = head;
    for (int i = 0; i < draw_count && cur; i++, cur = cur->next) {
        const char *col = (cur->id == hot_id)      ? GREEN  :
                          (cur->val == find_val)    ? YELLOW :
                                                      "";
        /* compute value width */
        int tmp = (cur->val < 0) ? -(cur->val) : cur->val;
        int vw  = (cur->val < 0) ? 1 : 0;
        do { vw++; tmp /= 10; } while (tmp);
        if (vw < 3) vw = 3;
        int iw = vw + 2;  /* inner width (value + spaces) */

        snprintf(cells[ci].top, 64, "%s┌", col);
        for (int j = 0; j < iw; j++) strcat(cells[ci].top, "─");
        strcat(cells[ci].top, "┐" RST);

        snprintf(cells[ci].mid, 128, "%s│" RST " %*d " "%s│" RST,
                 col, vw, cur->val, col);

        snprintf(cells[ci].bot, 64, "%s└", col);
        for (int j = 0; j < iw; j++) strcat(cells[ci].bot, "─");
        strcat(cells[ci].bot, "┘" RST);

        cells[ci].w = iw + 2;
        ci++;
    }

    if (length > MAX_DRAW) {
        /* ellipsis cell */
        int omitted = length - MAX_DRAW;
        snprintf(cells[ci].top, 64, DIM "┌──────────┐" RST);
        snprintf(cells[ci].mid, 128, DIM "│ +%-6d │" RST, omitted);
        snprintf(cells[ci].bot, 64, DIM "└──────────┘" RST);
        cells[ci].w = 12;
        ci++;
    }

    /* TAIL sentinel */
    {
        const char *col = BLUE;
        snprintf(cells[ci].top, 64, "%s┌──────┐" RST, col);
        snprintf(cells[ci].mid, 128, "%s│" BOLD " TAIL " "%s│" RST, col, col);
        snprintf(cells[ci].bot, 64, "%s└──────┘" RST, col);
        cells[ci].w = 8;
        ci++;
    }

    /* Print all cells as three rows, prefixed with "  " */
    /* top row */
    printf("  ");
    for (int i = 0; i < ci; i++) {
        printf("%s", cells[i].top);
        if (i < ci - 1) printf(DIM "     " RST);
    }
    printf("\n");

    /* mid row (with connectors) */
    printf("  ");
    for (int i = 0; i < ci; i++) {
        printf("%s", cells[i].mid);
        if (i < ci - 1) printf(DIM " ⟺  " RST);
    }
    printf("\n");

    /* bot row */
    printf("  ");
    for (int i = 0; i < ci; i++) {
        printf("%s", cells[i].bot);
        if (i < ci - 1) printf(DIM "     " RST);
    }
    printf("\n");

    free(cells);

    printf("\n  " BOLD "Length: " RST "%d node%s\n\n",
           length, length == 1 ? "" : "s");
}

/* ── Banner ─────────────────────────────────────────────────────────────── */
static void banner(void) {
    printf(CYAN BOLD
        "╔═══════════════════════════════════════════════════╗\n"
        "║       Doubly-Linked List Visualiser              ║\n"
        "╚═══════════════════════════════════════════════════╝\n"
        RST);
    printf(DIM
        "  Commands:\n"
        "    push_front N       push_back N     pop_front     pop_back\n"
        "    insert_at POS N    delete_at POS   reverse       find N\n"
        "    clear              quit\n"
        RST "\n");
}

/* ── String trim ────────────────────────────────────────────────────────── */
static void trim(char *s) {
    int i = 0;
    while (s[i] && isspace((unsigned char)s[i])) i++;
    if (i) memmove(s, s + i, strlen(s) - i + 1);
    int n = (int)strlen(s);
    while (n > 0 && isspace((unsigned char)s[n-1])) s[--n] = '\0';
}

/* ── Main ───────────────────────────────────────────────────────────────── */
int main(void) {
    banner();
    draw_list();

    char line[256];
    while (1) {
        printf(CYAN "dll> " RST);
        fflush(stdout);

        if (!fgets(line, sizeof line, stdin)) break;
        trim(line);
        if (!*line) { draw_list(); continue; }

        find_val = -999999;   /* clear find highlight on new command */

        /* ── push_front ── */
        if (strncmp(line, "push_front", 10) == 0) {
            int v;
            if (sscanf(line + 10, "%d", &v) == 1) {
                push_front(v);
                printf(GREEN "  ✓ push_front %d\n" RST, v);
            } else printf(RED "  Usage: push_front <N>\n" RST);

        /* ── push_back ── */
        } else if (strncmp(line, "push_back", 9) == 0) {
            int v;
            if (sscanf(line + 9, "%d", &v) == 1) {
                push_back(v);
                printf(GREEN "  ✓ push_back %d\n" RST, v);
            } else printf(RED "  Usage: push_back <N>\n" RST);

        /* ── pop_front ── */
        } else if (strcmp(line, "pop_front") == 0) {
            if (pop_front()) printf(YELLOW "  ✓ Removed front node\n" RST);
            else             printf(RED    "  List is empty\n" RST);

        /* ── pop_back ── */
        } else if (strcmp(line, "pop_back") == 0) {
            if (pop_back()) printf(YELLOW "  ✓ Removed back node\n" RST);
            else            printf(RED    "  List is empty\n" RST);

        /* ── insert_at ── */
        } else if (strncmp(line, "insert_at", 9) == 0) {
            int pos, v;
            if (sscanf(line + 9, "%d %d", &pos, &v) == 2) {
                if (insert_at(pos, v))
                    printf(GREEN "  ✓ Inserted %d at index %d\n" RST, v, pos);
                else
                    printf(RED "  Index %d out of range (length=%d)\n" RST,
                           pos, length);
            } else printf(RED "  Usage: insert_at <pos> <N>\n" RST);

        /* ── delete_at ── */
        } else if (strncmp(line, "delete_at", 9) == 0) {
            int pos;
            if (sscanf(line + 9, "%d", &pos) == 1) {
                if (delete_at(pos))
                    printf(YELLOW "  ✓ Deleted node at index %d\n" RST, pos);
                else
                    printf(RED "  Index %d out of range (length=%d)\n" RST,
                           pos, length);
            } else printf(RED "  Usage: delete_at <pos>\n" RST);

        /* ── reverse ── */
        } else if (strcmp(line, "reverse") == 0) {
            reverse();
            printf(YELLOW "  ✓ List reversed\n" RST);

        /* ── find ── */
        } else if (strncmp(line, "find", 4) == 0 && (line[4] == ' ' || !line[4])) {
            int v;
            if (sscanf(line + 4, "%d", &v) == 1) {
                int found = 0;
                int idx = 0;
                for (Node *c = head; c; c = c->next, idx++) {
                    if (c->val == v) { found = 1; break; }
                }
                if (found) {
                    find_val = v;
                    printf(YELLOW "  ✓ Found %d at index %d (shown in yellow)\n" RST, v, idx);
                } else {
                    printf(RED "  %d not in list\n" RST, v);
                }
            } else printf(RED "  Usage: find <N>\n" RST);

        /* ── clear ── */
        } else if (strcmp(line, "clear") == 0) {
            clear_list();
            printf(YELLOW "  ✓ List cleared\n" RST);

        /* ── quit ── */
        } else if (strcmp(line, "quit") == 0 || strcmp(line, "q") == 0) {
            printf(DIM "  Goodbye!\n" RST);
            clear_list();
            return 0;

        } else {
            printf(RED "  Unknown command. Type commands shown above.\n" RST);
        }

        draw_list();
    }

    clear_list();
    return 0;
}
