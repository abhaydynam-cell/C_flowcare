#include "cooler.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

// ── Priority Calculation ──────────────────────────────────────────────────────
// score = (usageWeight*30) + (conditionWeight*40) + (daysSinceClean*0.5)
double calcPriority(UsageLevel u, Condition c, int days) {
    return (u * 30.0) + (c * 40.0) + (days * 0.5);
}

int calcDaysSince(const char *dateStr) {
    struct tm t = {0};
    sscanf(dateStr, "%d-%d-%d", &t.tm_year, &t.tm_mon, &t.tm_mday);
    t.tm_year -= 1900;
    t.tm_mon  -= 1;
    time_t then = mktime(&t);
    time_t now  = time(NULL);
    double diff = difftime(now, then);
    return (int)(diff / 86400.0);
}

AlertLevel getAlertLevel(double score) {
    if (score >= 150.0) return CRITICAL;
    if (score >= 100.0) return WARNING;
    return SAFE;
}

void enrichCooler(Cooler *c) {
    c->daysSinceClean = calcDaysSince(c->lastCleaningDate);
    c->priorityScore  = calcPriority(c->usageLevel, c->condition, c->daysSinceClean);
    c->alertLevel     = getAlertLevel(c->priorityScore);
}

// ── Store Operations ──────────────────────────────────────────────────────────
void store_init(CoolerStore *store) {
    store->count = 0;
    memset(store->coolers, 0, sizeof(store->coolers));
}

int store_add(CoolerStore *store, Cooler c) {
    if (store->count >= MAX_COOLERS) return -1;
    if (store_find(store, c.id) != NULL) return -2; // duplicate
    enrichCooler(&c);
    store->coolers[store->count++] = c;
    return 0;
}

int store_remove(CoolerStore *store, const char *id) {
    for (int i = 0; i < store->count; i++) {
        if (strcmp(store->coolers[i].id, id) == 0) {
            for (int j = i; j < store->count - 1; j++)
                store->coolers[j] = store->coolers[j+1];
            store->count--;
            return 1;
        }
    }
    return 0;
}

Cooler *store_find(CoolerStore *store, const char *id) {
    for (int i = 0; i < store->count; i++)
        if (strcmp(store->coolers[i].id, id) == 0)
            return &store->coolers[i];
    return NULL;
}

void store_update(CoolerStore *store, Cooler updated) {
    for (int i = 0; i < store->count; i++) {
        if (strcmp(store->coolers[i].id, updated.id) == 0) {
            enrichCooler(&updated);
            store->coolers[i] = updated;
            return;
        }
    }
}

void store_refresh_all(CoolerStore *store) {
    for (int i = 0; i < store->count; i++)
        enrichCooler(&store->coolers[i]);
}

// ── Sorting ───────────────────────────────────────────────────────────────────
static int cmp_priority_desc(const void *a, const void *b) {
    const Cooler *ca = (const Cooler *)a;
    const Cooler *cb = (const Cooler *)b;
    if (cb->priorityScore > ca->priorityScore) return  1;
    if (cb->priorityScore < ca->priorityScore) return -1;
    return 0;
}
static int cmp_id_asc(const void *a, const void *b) {
    return strcmp(((Cooler*)a)->id, ((Cooler*)b)->id);
}
static int cmp_date_asc(const void *a, const void *b) {
    return strcmp(((Cooler*)a)->lastCleaningDate, ((Cooler*)b)->lastCleaningDate);
}

void sort_by_priority(CoolerStore *store, Cooler *out, int *outCount) {
    *outCount = store->count;
    memcpy(out, store->coolers, store->count * sizeof(Cooler));
    qsort(out, *outCount, sizeof(Cooler), cmp_priority_desc);
}

void sort_by_id(CoolerStore *store, Cooler *out, int *outCount) {
    *outCount = store->count;
    memcpy(out, store->coolers, store->count * sizeof(Cooler));
    qsort(out, *outCount, sizeof(Cooler), cmp_id_asc);
}

void sort_by_date(CoolerStore *store, Cooler *out, int *outCount) {
    *outCount = store->count;
    memcpy(out, store->coolers, store->count * sizeof(Cooler));
    qsort(out, *outCount, sizeof(Cooler), cmp_date_asc);
}

// ── Searching ─────────────────────────────────────────────────────────────────
Cooler *binary_search_by_id(Cooler *sorted, int count, const char *targetId) {
    int lo = 0, hi = count - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        int cmp = strcmp(sorted[mid].id, targetId);
        if      (cmp < 0) lo = mid + 1;
        else if (cmp > 0) hi = mid - 1;
        else              return &sorted[mid];
    }
    return NULL;
}

void search_by_location(CoolerStore *store, const char *keyword, Cooler *out, int *outCount) {
    *outCount = 0;
    for (int i = 0; i < store->count; i++) {
        if (strstr(store->coolers[i].location, keyword) != NULL)
            out[(*outCount)++] = store->coolers[i];
    }
}

void filter_by_alert(CoolerStore *store, AlertLevel level, Cooler *out, int *outCount) {
    *outCount = 0;
    for (int i = 0; i < store->count; i++)
        if (store->coolers[i].alertLevel == level)
            out[(*outCount)++] = store->coolers[i];
}

// ── Priority Queue (linked list, sorted insert) ────────────────────────────────
void pq_init(PriorityQueue *pq) { pq->head = NULL; pq->size = 0; }

void pq_push(PriorityQueue *pq, Cooler c) {
    PQNode *node = (PQNode *)malloc(sizeof(PQNode));
    node->cooler = c;
    node->next   = NULL;

    // Insert in descending priority order
    if (pq->head == NULL || c.priorityScore > pq->head->cooler.priorityScore) {
        node->next = pq->head;
        pq->head   = node;
    } else {
        PQNode *cur = pq->head;
        while (cur->next && cur->next->cooler.priorityScore >= c.priorityScore)
            cur = cur->next;
        node->next = cur->next;
        cur->next  = node;
    }
    pq->size++;
}

Cooler pq_pop(PriorityQueue *pq) {
    PQNode *top = pq->head;
    Cooler  c   = top->cooler;
    pq->head    = top->next;
    free(top);
    pq->size--;
    return c;
}

Cooler pq_peek(PriorityQueue *pq) { return pq->head->cooler; }

void pq_free(PriorityQueue *pq) {
    PQNode *cur = pq->head;
    while (cur) { PQNode *next = cur->next; free(cur); cur = next; }
    pq->head = NULL; pq->size = 0;
}

void pq_top_n(PriorityQueue *pq, int n, Cooler *out, int *outCount) {
    // Copy queue, pop top-n
    PriorityQueue copy = {NULL, 0};
    PQNode *cur = pq->head;
    while (cur) { pq_push(&copy, cur->cooler); cur = cur->next; }
    *outCount = 0;
    while (copy.size > 0 && *outCount < n)
        out[(*outCount)++] = pq_pop(&copy);
    pq_free(&copy);
}

// ── File I/O ──────────────────────────────────────────────────────────────────
static const char *usage_str(UsageLevel u) {
    return u == HIGH ? "HIGH" : u == MEDIUM ? "MEDIUM" : "LOW";
}
static const char *cond_str(Condition c) {
    return c == POOR ? "POOR" : c == FAIR ? "FAIR" : "GOOD";
}
static UsageLevel parse_usage(const char *s) {
    if (strcmp(s,"HIGH")==0) return HIGH;
    if (strcmp(s,"MEDIUM")==0) return MEDIUM;
    return LOW;
}
static Condition parse_cond(const char *s) {
    if (strcmp(s,"POOR")==0) return POOR;
    if (strcmp(s,"FAIR")==0) return FAIR;
    return GOOD;
}

void file_save(const char *path, CoolerStore *store) {
    FILE *f = fopen(path, "w");
    if (!f) return;
    fprintf(f, "id,location,usageLevel,condition,lastCleaningDate\n");
    for (int i = 0; i < store->count; i++) {
        Cooler *c = &store->coolers[i];
        fprintf(f, "%s,%s,%s,%s,%s\n",
                c->id, c->location,
                usage_str(c->usageLevel),
                cond_str(c->condition),
                c->lastCleaningDate);
    }
    fclose(f);
}

void file_load(const char *path, CoolerStore *store) {
    FILE *f = fopen(path, "r");
    if (!f) return;
    char line[256]; int lineNum = 0;
    while (fgets(line, sizeof(line), f)) {
        lineNum++;
        if (lineNum == 1) continue; // skip header
        line[strcspn(line, "\n")] = 0;
        if (strlen(line) < 5) continue;

        char id[16], loc[64], uStr[16], cStr[16], date[12];
        if (sscanf(line, "%15[^,],%63[^,],%15[^,],%15[^,],%11s",
                   id, loc, uStr, cStr, date) == 5) {
            Cooler c = {0};
            strncpy(c.id, id, 15);
            strncpy(c.location, loc, 63);
            strncpy(c.lastCleaningDate, date, 11);
            c.usageLevel = parse_usage(uStr);
            c.condition  = parse_cond(cStr);
            store_add(store, c);
        }
    }
    fclose(f);
}

// ── History ───────────────────────────────────────────────────────────────────
void history_add(HistoryStore *hist, const char *coolerId, const char *action,
                 const char *details, const char *by) {
    if (hist->count >= MAX_HISTORY) {
        // Shift out oldest
        memmove(&hist->entries[0], &hist->entries[1],
                (MAX_HISTORY-1) * sizeof(HistoryEntry));
        hist->count = MAX_HISTORY - 1;
    }
    HistoryEntry *e = &hist->entries[hist->count++];
    strncpy(e->coolerId,    coolerId, 15);
    strncpy(e->action,      action,   31);
    strncpy(e->details,     details,  127);
    strncpy(e->performedBy, by,       31);

    time_t now = time(NULL);
    struct tm *t = localtime(&now);
    strftime(e->timestamp, sizeof(e->timestamp), "%Y-%m-%dT%H:%M:%S", t);
}

void history_save(const char *path, HistoryStore *hist) {
    FILE *f = fopen(path, "w");
    if (!f) return;
    for (int i = 0; i < hist->count; i++) {
        HistoryEntry *e = &hist->entries[i];
        fprintf(f, "%s|%s|%s|%s|%s\n",
                e->coolerId, e->action, e->details, e->performedBy, e->timestamp);
    }
    fclose(f);
}

void history_load(const char *path, HistoryStore *hist) {
    FILE *f = fopen(path, "r");
    if (!f) return;
    char line[256];
    while (fgets(line, sizeof(line), f) && hist->count < MAX_HISTORY) {
        line[strcspn(line, "\n")] = 0;
        HistoryEntry *e = &hist->entries[hist->count];
        if (sscanf(line, "%15[^|]|%31[^|]|%127[^|]|%31[^|]|%31s",
                   e->coolerId, e->action, e->details, e->performedBy, e->timestamp) == 5)
            hist->count++;
    }
    fclose(f);
}

// ── JSON Serialization ────────────────────────────────────────────────────────
static const char *alert_str(AlertLevel a) {
    return a == CRITICAL ? "CRITICAL" : a == WARNING ? "WARNING" : "SAFE";
}

void cooler_to_json(const Cooler *c, char *buf, int bufSize) {
    snprintf(buf, bufSize,
        "{\"id\":\"%s\",\"location\":\"%s\",\"usageLevel\":\"%s\","
        "\"condition\":\"%s\",\"lastCleaningDate\":\"%s\","
        "\"priorityScore\":%.1f,\"daysSinceClean\":%d,\"alertLevel\":\"%s\"}",
        c->id, c->location, usage_str(c->usageLevel),
        cond_str(c->condition), c->lastCleaningDate,
        c->priorityScore, c->daysSinceClean, alert_str(c->alertLevel));
}

void store_to_json_array(CoolerStore *store, char *buf, int bufSize) {
    Cooler sorted[MAX_COOLERS]; int count = 0;
    sort_by_priority(store, sorted, &count);

    int pos = 0;
    pos += snprintf(buf + pos, bufSize - pos, "[");
    for (int i = 0; i < count; i++) {
        char tmp[512];
        cooler_to_json(&sorted[i], tmp, sizeof(tmp));
        pos += snprintf(buf + pos, bufSize - pos, "%s%s", i > 0 ? "," : "", tmp);
    }
    snprintf(buf + pos, bufSize - pos, "]");
}

void stats_to_json(CoolerStore *store, char *buf, int bufSize) {
    store_refresh_all(store);
    int total = store->count, crit = 0, warn = 0, safe = 0;
    int high = 0, medium = 0, low = 0, poor = 0, fair = 0, good = 0;
    double totalScore = 0;

    for (int i = 0; i < store->count; i++) {
        Cooler *c = &store->coolers[i];
        if (c->alertLevel == CRITICAL) crit++;
        else if (c->alertLevel == WARNING) warn++;
        else safe++;
        if (c->usageLevel == HIGH) high++;
        else if (c->usageLevel == MEDIUM) medium++;
        else low++;
        if (c->condition == POOR) poor++;
        else if (c->condition == FAIR) fair++;
        else good++;
        totalScore += c->priorityScore;
    }
    double avg = total > 0 ? totalScore / total : 0;

    snprintf(buf, bufSize,
        "{\"total\":%d,\"critical\":%d,\"warning\":%d,\"safe\":%d,"
        "\"avgScore\":\"%.1f\","
        "\"usageBreakdown\":{\"HIGH\":%d,\"MEDIUM\":%d,\"LOW\":%d},"
        "\"condBreakdown\":{\"POOR\":%d,\"FAIR\":%d,\"GOOD\":%d}}",
        total, crit, warn, safe, avg, high, medium, low, poor, fair, good);
}

void history_to_json(HistoryStore *hist, const char *filterCoolerId, char *buf, int bufSize) {
    int pos = 0;
    pos += snprintf(buf + pos, bufSize - pos, "[");
    int first = 1, count = 0;
    // Most recent first (reverse)
    for (int i = hist->count - 1; i >= 0 && count < 100; i--) {
        HistoryEntry *e = &hist->entries[i];
        if (filterCoolerId && strlen(filterCoolerId) > 0 &&
            strcmp(e->coolerId, filterCoolerId) != 0) continue;
        pos += snprintf(buf + pos, bufSize - pos,
            "%s{\"coolerId\":\"%s\",\"action\":\"%s\","
            "\"details\":\"%s\",\"performedBy\":\"%s\",\"timestamp\":\"%s\"}",
            first ? "" : ",",
            e->coolerId, e->action, e->details, e->performedBy, e->timestamp);
        first = 0; count++;
    }
    snprintf(buf + pos, bufSize - pos, "]");
}

void schedule_to_json(CoolerStore *store, char *buf, int bufSize) {
    Cooler sorted[MAX_COOLERS]; int count = 0;
    sort_by_priority(store, sorted, &count);

    time_t now = time(NULL);
    int pos = 0;
    pos += snprintf(buf + pos, bufSize - pos, "[");
    for (int i = 0; i < count; i++) {
        Cooler *c = &sorted[i];
        time_t due = now + (i * 2 * 86400);
        struct tm *dt = localtime(&due);
        char dueStr[12];
        strftime(dueStr, sizeof(dueStr), "%Y-%m-%d", dt);
        pos += snprintf(buf + pos, bufSize - pos,
            "%s{\"coolerId\":\"%s\",\"location\":\"%s\","
            "\"priorityScore\":%.1f,\"alertLevel\":\"%s\","
            "\"dueDate\":\"%s\",\"assignedTo\":\"Technician\",\"status\":\"PENDING\"}",
            i > 0 ? "," : "",
            c->id, c->location, c->priorityScore, alert_str(c->alertLevel), dueStr);
    }
    snprintf(buf + pos, bufSize - pos, "]");
}
