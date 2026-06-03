# Doubly-Linked List Visualiser in C

An **interactive doubly-linked list** that supports the full set of push, pop, insert, delete, and reverse operations while drawing each node as a **box with bidirectional arrows** in your terminal.

Written in pure C with no external dependencies. Part of the Corg-Labs collection.

---

# Features
- Push/pop at front and back, insert/delete at any index
- In-place list reversal
- Value search with yellow highlight
- Visual rendering: `[HEAD] ⟺ [val] ⟺ [val] ⟺ [TAIL]`
- Most-recently-modified node highlighted in green
- Automatically abbreviates lists longer than 20 nodes with a `[+N]` cell
- Per-node monotonic ID tracks insertion order for highlight logic

---

# Tutorial

## 1. The Node Structure

Each node carries a value, a monotonically increasing insertion `id` (used for the green "hot" highlight), and both `prev` and `next` pointers — the two links that make it *doubly* linked.

```c
typedef struct Node {
    int          val;
    int          id;        /* monotonically-increasing insertion ID */
    struct Node *prev, *next;
} Node;
```

Three globals track list state:

```c
static Node *head    = NULL;
static Node *tail    = NULL;
static int   length  = 0;
static int   hot_id  = -1;     /* id of most-recently changed node */
```

## 2. The Core Insertion Primitive

All insertion operations reduce to a single `insert_before(node, ref)` helper. If `ref` is `NULL` the node is appended; otherwise it is spliced in front of `ref`. This avoids duplicating pointer surgery in every operation.

```c
static void insert_before(Node *n, Node *ref) {
    if (!ref) {                       /* append at tail */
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
```

## 3. Push and Pop Operations

`push_front` and `push_back` both call `insert_before`, differing only in which reference node they pass.

```c
static void push_front(int v) {
    Node *n = mknode(v);
    insert_before(n, head);   /* insert before current head */
    hot_id = n->id;
}

static void push_back(int v) {
    Node *n = mknode(v);
    insert_before(n, NULL);   /* NULL means append */
    hot_id = n->id;
}
```

The `unlink` helper handles the symmetric pointer fixup for removal, keeping `head`, `tail`, and `length` consistent:

```c
static void unlink(Node *n) {
    if (n->prev) n->prev->next = n->next;
    else         head = n->next;
    if (n->next) n->next->prev = n->prev;
    else         tail = n->prev;
    length--;
    free(n);
}
```

## 4. Arbitrary Index Insert and Delete

`node_at(pos)` walks forward from `head` to find the node at 0-based index `pos`. It is used by both `insert_at` and `delete_at`.

```c
static Node *node_at(int pos) {
    if (pos < 0 || pos >= length) return NULL;
    Node *cur = head;
    for (int i = 0; i < pos; i++) cur = cur->next;
    return cur;
}

static int insert_at(int pos, int v) {
    if (pos < 0 || pos > length) return 0;
    Node *ref = (pos == length) ? NULL : node_at(pos);
    Node *n   = mknode(v);
    insert_before(n, ref);
    hot_id = n->id;
    return 1;
}
```

## 5. In-Place Reversal

Reversal swaps each node's `next` and `prev` pointers in a single forward pass, then updates the global `head`.

```c
static void reverse(void) {
    Node *cur = head;
    tail = head;           /* old head becomes new tail */
    while (cur) {
        Node *tmp  = cur->next;
        cur->next  = cur->prev;
        cur->prev  = tmp;
        if (!tmp) head = cur;   /* last node processed is new head */
        cur = tmp;
    }
    hot_id = -1;
}
```

## 6. Visual Rendering — Drawing Boxes

The visualiser builds an array of `Cell` structs, each holding three strings: `top`, `mid`, and `bot`. After building all cells the renderer prints them in three passes (one per row) with `⟺` connectors between cells on the middle row.

```c
typedef struct { char top[64]; char mid[128]; char bot[64]; int w; } Cell;
```

Each value cell is constructed like this:

```c
/* box top:    ┌─────┐  */
snprintf(cells[ci].top, 64, "%s┌", col);
for (int j = 0; j < iw; j++) strcat(cells[ci].top, "─");
strcat(cells[ci].top, "┐" RST);

/* box middle: │  42  │  */
snprintf(cells[ci].mid, 128, "%s│" RST " %*d " "%s│" RST,
         col, vw, cur->val, col);

/* box bottom: └─────┘  */
snprintf(cells[ci].bot, 64, "%s└", col);
for (int j = 0; j < iw; j++) strcat(cells[ci].bot, "─");
strcat(cells[ci].bot, "┘" RST);
```

The colour `col` is set to `GREEN` for the hot node and `YELLOW` for a found-by-search node, otherwise blank.

## 7. The REPL Command Loop

Every command follows the same pattern: parse tokens with `sscanf`, call the matching operation, call `draw_list()`.

```c
while (1) {
    printf(CYAN "dll> " RST);
    fflush(stdout);
    if (!fgets(line, sizeof line, stdin)) break;
    trim(line);

    find_val = -999999;  /* clear search highlight on any new command */

    if (strncmp(line, "push_front", 10) == 0) {
        int v;
        if (sscanf(line + 10, "%d", &v) == 1) push_front(v);
    } else if (strncmp(line, "push_back", 9) == 0) { /* ... */ }
      else if (strcmp(line, "reverse") == 0) { reverse(); }
      /* ... */

    draw_list();
}
```

---

# Build
```
gcc linked.c -o linked
```

# Run
```
./linked
```

# Controls

| Command | Action |
|---|---|
| `push_front N` | Prepend N to the list |
| `push_back N` | Append N to the list |
| `pop_front` | Remove the first element |
| `pop_back` | Remove the last element |
| `insert_at POS N` | Insert N before index POS (0-based) |
| `delete_at POS` | Remove node at index POS |
| `reverse` | Reverse the list in-place |
| `find N` | Highlight node with value N in yellow |
| `clear` | Remove all nodes |
| `quit` / `q` | Exit |

---

# Concepts Practiced
- Doubly-linked list pointer surgery (insert, unlink)
- Unified `insert_before` primitive reduces code duplication
- In-place list reversal via pointer-swap pass
- Building a terminal box-drawing visualiser with ANSI colours
- Monotonic ID tagging for highlight tracking without a search scan
- Dynamic memory management: `calloc` per node, `free` on removal

---

# Dependencies
Standard C libraries only: `stdio.h`, `stdlib.h`, `string.h`, `ctype.h`
