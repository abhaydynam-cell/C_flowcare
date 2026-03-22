#ifndef COOLER_H
#define COOLER_H

#include <time.h>

// ── Enums ─────────────────────────────────────────────────────────────────────
typedef enum { LOW = 1, MEDIUM = 2, HIGH = 3 } UsageLevel;
typedef enum { GOOD = 1, FAIR = 2, POOR = 3  } Condition;
typedef enum { SAFE, WARNING, CRITICAL         } AlertLevel;

// ── Cooler Struct ─────────────────────────────────────────────────────────────
typedef struct {
    char       id[16];
    char       location[64];
    UsageLevel usageLevel;
    Condition  condition;
    char       lastCleaningDate[12]; // "YYYY-MM-DD"
    double     priorityScore;
    int        daysSinceClean;
    AlertLevel alertLevel;
} Cooler;

// ── Priority Queue Node ───────────────────────────────────────────────────────
typedef struct PQNode {
    Cooler        cooler;
    struct PQNode *next;
} PQNode;

typedef struct {
    PQNode *head;
    int     size;
} PriorityQueue;

// ── Cooler Store (flat array) ─────────────────────────────────────────────────
#define MAX_COOLERS 256

typedef struct {
    Cooler coolers[MAX_COOLERS];
    int    count;
} CoolerStore;

// ── History Entry ─────────────────────────────────────────────────────────────
#define MAX_HISTORY 500

typedef struct {
    char coolerId[16];
    char action[32];
    char details[128];
    char performedBy[32];
    char timestamp[32];
} HistoryEntry;

typedef struct {
    HistoryEntry entries[MAX_HISTORY];
    int          count;
} HistoryStore;

// ── Function Declarations ─────────────────────────────────────────────────────

// Priority & alert
double     calcPriority(UsageLevel u, Condition c, int daysSinceClean);
int        calcDaysSince(const char *dateStr);
AlertLevel getAlertLevel(double score);
void       enrichCooler(Cooler *c);

// Store operations
void   store_init(CoolerStore *store);
int    store_add(CoolerStore *store, Cooler c);
int    store_remove(CoolerStore *store, const char *id);
Cooler *store_find(CoolerStore *store, const char *id);
void   store_update(CoolerStore *store, Cooler updated);
void   store_refresh_all(CoolerStore *store);

// Sorting
void sort_by_priority(CoolerStore *store, Cooler *out, int *outCount);
void sort_by_id(CoolerStore *store, Cooler *out, int *outCount);
void sort_by_date(CoolerStore *store, Cooler *out, int *outCount);

// Searching
Cooler *binary_search_by_id(Cooler *sorted, int count, const char *targetId);
void    search_by_location(CoolerStore *store, const char *keyword, Cooler *out, int *outCount);
void    filter_by_alert(CoolerStore *store, AlertLevel level, Cooler *out, int *outCount);

// Priority Queue
void   pq_init(PriorityQueue *pq);
void   pq_push(PriorityQueue *pq, Cooler c);
Cooler pq_pop(PriorityQueue *pq);
Cooler pq_peek(PriorityQueue *pq);
void   pq_free(PriorityQueue *pq);
void   pq_top_n(PriorityQueue *pq, int n, Cooler *out, int *outCount);

// File I/O
void file_save(const char *path, CoolerStore *store);
void file_load(const char *path, CoolerStore *store);
void history_save(const char *path, HistoryStore *hist);
void history_load(const char *path, HistoryStore *hist);

// History
void history_add(HistoryStore *hist, const char *coolerId, const char *action,
                 const char *details, const char *by);

// JSON serialization
void cooler_to_json(const Cooler *c, char *buf, int bufSize);
void store_to_json_array(CoolerStore *store, char *buf, int bufSize);
void stats_to_json(CoolerStore *store, char *buf, int bufSize);
void history_to_json(HistoryStore *hist, const char *filterCoolerId, char *buf, int bufSize);
void schedule_to_json(CoolerStore *store, char *buf, int bufSize);

#endif // COOLER_H
