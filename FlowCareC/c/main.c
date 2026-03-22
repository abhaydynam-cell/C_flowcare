#include "cooler.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <emscripten/emscripten.h>

// ── Global State ──────────────────────────────────────────────────────────────
static CoolerStore  g_store;
static HistoryStore g_history;
static char         g_buf[65536]; // shared output buffer

// ── Seed Sample Data ──────────────────────────────────────────────────────────
static void seed_sample_data() {
    Cooler c = {0};

    #define ADD(ID, LOC, U, COND, DATE) \
        memset(&c, 0, sizeof(c)); \
        strncpy(c.id, ID, 15); strncpy(c.location, LOC, 63); \
        c.usageLevel = U; c.condition = COND; \
        strncpy(c.lastCleaningDate, DATE, 11); \
        store_add(&g_store, c);

    // Calculate dates relative to today
    time_t now = time(NULL);
    char d[12];
    struct tm *t;

    #define DAYS_AGO(n) (now - (n) * 86400)

    t = localtime(&(time_t){DAYS_AGO(45)}); strftime(d,12,"%Y-%m-%d",t);
    ADD("C001","Block-A Ground Floor",  HIGH,   POOR,  d)
    t = localtime(&(time_t){DAYS_AGO(20)}); strftime(d,12,"%Y-%m-%d",t);
    ADD("C002","Block-B Cafeteria",     HIGH,   FAIR,  d)
    t = localtime(&(time_t){DAYS_AGO(10)}); strftime(d,12,"%Y-%m-%d",t);
    ADD("C003","Admin Block 1st Floor", MEDIUM, GOOD,  d)
    t = localtime(&(time_t){DAYS_AGO(5)});  strftime(d,12,"%Y-%m-%d",t);
    ADD("C004","Library Entrance",      LOW,    GOOD,  d)
    t = localtime(&(time_t){DAYS_AGO(60)}); strftime(d,12,"%Y-%m-%d",t);
    ADD("C005","Block-C Lab Corridor",  HIGH,   POOR,  d)
    t = localtime(&(time_t){DAYS_AGO(30)}); strftime(d,12,"%Y-%m-%d",t);
    ADD("C006","Sports Complex",        MEDIUM, FAIR,  d)
    t = localtime(&(time_t){DAYS_AGO(25)}); strftime(d,12,"%Y-%m-%d",t);
    ADD("C007","Hostel Block-D",        HIGH,   FAIR,  d)
    t = localtime(&(time_t){DAYS_AGO(3)});  strftime(d,12,"%Y-%m-%d",t);
    ADD("C008","Main Gate Reception",   LOW,    GOOD,  d)
}

// ── Exported Functions (called from JavaScript) ───────────────────────────────

EMSCRIPTEN_KEEPALIVE
void fc_init() {
    store_init(&g_store);
    memset(&g_history, 0, sizeof(g_history));
    seed_sample_data();
}

// GET all coolers as JSON array sorted by priority
EMSCRIPTEN_KEEPALIVE
const char* fc_get_coolers() {
    store_refresh_all(&g_store);
    store_to_json_array(&g_store, g_buf, sizeof(g_buf));
    return g_buf;
}

// GET single cooler by ID
EMSCRIPTEN_KEEPALIVE
const char* fc_get_cooler(const char *id) {
    Cooler *c = store_find(&g_store, id);
    if (!c) return "{\"error\":\"Not found\"}";
    enrichCooler(c);
    cooler_to_json(c, g_buf, sizeof(g_buf));
    return g_buf;
}

// ADD cooler: id, location, usageLevel(1-3), condition(1-3), lastCleaningDate
EMSCRIPTEN_KEEPALIVE
const char* fc_add_cooler(const char *id, const char *location,
                           int usageLevel, int condition,
                           const char *lastCleaningDate) {
    Cooler c = {0};
    strncpy(c.id,               id,              15);
    strncpy(c.location,         location,        63);
    strncpy(c.lastCleaningDate, lastCleaningDate, 11);
    c.usageLevel = (UsageLevel)usageLevel;
    c.condition  = (Condition)condition;

    int result = store_add(&g_store, c);
    if (result == -2) return "{\"error\":\"ID already exists\"}";
    if (result == -1) return "{\"error\":\"Store full\"}";

    history_add(&g_history, id, "ADDED", location, "User");
    enrichCooler(store_find(&g_store, id));
    cooler_to_json(store_find(&g_store, id), g_buf, sizeof(g_buf));
    return g_buf;
}

// UPDATE cooler
EMSCRIPTEN_KEEPALIVE
const char* fc_update_cooler(const char *id, const char *location,
                              int usageLevel, int condition,
                              const char *lastCleaningDate) {
    Cooler *existing = store_find(&g_store, id);
    if (!existing) return "{\"error\":\"Not found\"}";

    strncpy(existing->location,         location,        63);
    strncpy(existing->lastCleaningDate, lastCleaningDate, 11);
    existing->usageLevel = (UsageLevel)usageLevel;
    existing->condition  = (Condition)condition;
    enrichCooler(existing);

    char detail[128];
    snprintf(detail, sizeof(detail), "Updated: usage=%d cond=%d", usageLevel, condition);
    history_add(&g_history, id, "UPDATED", detail, "User");

    cooler_to_json(existing, g_buf, sizeof(g_buf));
    return g_buf;
}

// DELETE cooler
EMSCRIPTEN_KEEPALIVE
const char* fc_delete_cooler(const char *id) {
    Cooler *c = store_find(&g_store, id);
    if (!c) return "{\"error\":\"Not found\"}";
    char loc[64]; strncpy(loc, c->location, 63);
    store_remove(&g_store, id);
    char detail[128];
    snprintf(detail, sizeof(detail), "Removed from %s", loc);
    history_add(&g_history, id, "DELETED", detail, "User");
    snprintf(g_buf, sizeof(g_buf), "{\"message\":\"Deleted %s\"}", id);
    return g_buf;
}

// MARK SERVICED
EMSCRIPTEN_KEEPALIVE
const char* fc_service_cooler(const char *id, int newCondition, const char *performedBy) {
    Cooler *c = store_find(&g_store, id);
    if (!c) return "{\"error\":\"Not found\"}";

    // Set last cleaning date to today
    time_t now = time(NULL);
    struct tm *t = localtime(&now);
    strftime(c->lastCleaningDate, 12, "%Y-%m-%d", t);
    if (newCondition >= 1 && newCondition <= 3)
        c->condition = (Condition)newCondition;
    enrichCooler(c);

    char detail[128];
    snprintf(detail, sizeof(detail), "Serviced today. Condition: %d", c->condition);
    history_add(&g_history, id, "SERVICED", detail, performedBy);

    cooler_to_json(c, g_buf, sizeof(g_buf));
    return g_buf;
}

// GET stats
EMSCRIPTEN_KEEPALIVE
const char* fc_get_stats() {
    stats_to_json(&g_store, g_buf, sizeof(g_buf));
    return g_buf;
}

// GET history
EMSCRIPTEN_KEEPALIVE
const char* fc_get_history(const char *coolerId) {
    history_to_json(&g_history, coolerId, g_buf, sizeof(g_buf));
    return g_buf;
}

// GET schedule
EMSCRIPTEN_KEEPALIVE
const char* fc_get_schedule() {
    schedule_to_json(&g_store, g_buf, sizeof(g_buf));
    return g_buf;
}

// RUN alert check
EMSCRIPTEN_KEEPALIVE
const char* fc_run_alerts() {
    store_refresh_all(&g_store);
    int crit = 0, warn = 0, safe = 0;
    for (int i = 0; i < g_store.count; i++) {
        AlertLevel a = g_store.coolers[i].alertLevel;
        if (a == CRITICAL) crit++;
        else if (a == WARNING) warn++;
        else safe++;
    }
    history_add(&g_history, "SYSTEM", "ALERT_CHECK", "Manual check", "User");
    snprintf(g_buf, sizeof(g_buf),
        "{\"critical\":%d,\"warning\":%d,\"safe\":%d,"
        "\"message\":\"%d critical, %d warning, %d safe\"}",
        crit, warn, safe, crit, warn, safe);
    return g_buf;
}

// EXPORT CSV string
EMSCRIPTEN_KEEPALIVE
const char* fc_export_csv() {
    Cooler sorted[MAX_COOLERS]; int count = 0;
    sort_by_priority(&g_store, sorted, &count);

    int pos = 0;
    pos += snprintf(g_buf + pos, sizeof(g_buf) - pos,
        "ID,Location,Usage Level,Condition,Last Cleaned,Days Since Clean,Priority Score,Alert Level\n");
    for (int i = 0; i < count; i++) {
        Cooler *c = &sorted[i];
        const char *alrt = c->alertLevel==CRITICAL?"CRITICAL":c->alertLevel==WARNING?"WARNING":"SAFE";
        const char *ustr = c->usageLevel==HIGH?"HIGH":c->usageLevel==MEDIUM?"MEDIUM":"LOW";
        const char *cstr = c->condition==POOR?"POOR":c->condition==FAIR?"FAIR":"GOOD";
        pos += snprintf(g_buf + pos, sizeof(g_buf) - pos,
            "%s,\"%s\",%s,%s,%s,%d,%.1f,%s\n",
            c->id, c->location, ustr, cstr,
            c->lastCleaningDate, c->daysSinceClean,
            c->priorityScore, alrt);
    }
    return g_buf;
}

// SEARCH by location keyword
EMSCRIPTEN_KEEPALIVE
const char* fc_search_location(const char *keyword) {
    Cooler results[MAX_COOLERS]; int count = 0;
    search_by_location(&g_store, keyword, results, &count);

    int pos = snprintf(g_buf, sizeof(g_buf), "[");
    for (int i = 0; i < count; i++) {
        char tmp[512];
        cooler_to_json(&results[i], tmp, sizeof(tmp));
        pos += snprintf(g_buf + pos, sizeof(g_buf) - pos, "%s%s", i>0?",":"", tmp);
    }
    snprintf(g_buf + pos, sizeof(g_buf) - pos, "]");
    return g_buf;
}
