/*
 * Jigger — cocktail recipes on your wrist (Pebble Time 2 / emery).
 *
 * Watch side. Recipes live in a JIGGER1/JIGGER2 pack (see src/c/pack.h):
 *   - loaded from persistent storage at launch,
 *   - refreshed from the phone over AppMessage (chunked text),
 *   - stored locally so the app works standalone after the first sync.
 *
 * Phone side (src/pkjs/) owns importing: a bundled starter library plus
 * packs saved from the local config page (data: URI, config/index.html).
 *
 * UI:
 *   - Top level: a flat menu — Search first, then one row per folder
 *     (Favorites when non-empty, then categories alphabetically, then
 *     "Other"), each with a recipe-count subtitle, then "Sync from
 *     phone". Folders are real drill-down views, so large libraries
 *     never mean one long scroll.
 *   - Folder view: tapping a folder pushes a window listing that
 *     folder's recipes (folder title as the section header).
 *   - Search: its own window with a QWERTY touch keyboard (key engine
 *     adapted from TomBolger's PebbleMaps keyboard): a search bar shows
 *     the typed query, results filter live by name or category and
 *     appear only once you have typed. BACK taps act as backspace; a
 *     long BACK press (or Done/SELECT) leaves search.
 *   - Favorites: long-press a recipe (folder or search results) or
 *     long-press SELECT (detail) to toggle; persisted and forwarded to
 *     the phone so its copy of the pack stays in sync.
 *   - ScrollLayer detail view with ingredients and numbered steps.
 * Touch navigation is enabled so the touchscreen drives everything.
 */

#include <pebble.h>

#include "pack.h"
#include "kbgeom.h"

/* ------------------------------------------------------------------ */
/* Limits                                                              */
/* ------------------------------------------------------------------ */

#define PACK_MAX_BYTES 32768 /* must match src/pkjs/pack.js MAX_PACK_BYTES */
#define MAX_RECIPES 128     /* must match src/pkjs/pack.js MAX_RECIPES */
#define DETAIL_TEXT_MAX 4096

#define SYNC_TIMEOUT_MS 15000
#define OVERLAY_HIDE_MS 3500
/* The phone's JS environment can need a moment after a fresh launch;
 * retry the launch-time auto-sync a couple of times before giving up. */
#define AUTO_SYNC_MAX_RETRIES 2
#define AUTO_SYNC_RETRY_MS 2500

#define SEARCH_QUERY_MAX 24
#define MENU_HEADER_HEIGHT 26

/* QWERTY search keyboard (key engine adapted from TomBolger's PebbleMaps
 * keyboard, itself adapted from Pebblegram's pgkb): keys sit on a 20-unit
 * grid, taps go to the nearest key in the row (no dead zones), keys
 * commit on lift-off so you can slide to the right one, delete repeats
 * while held, and a preview bubble follows the finger. Key geometry and
 * hit testing live in the host-tested kbgeom module (src/c/kbgeom.c). */
#define KB_BAR_H 28
#define KB_RESULT_ROW_H 24
#define KB_MAX_RESULT_ROWS 3 /* tappable rows; the next row is the "+N more" hint */
#define KB_DELETE_REPEAT_DELAY_MS 450
#define KB_DELETE_REPEAT_MS 90

/* Persistent storage layout (key/value Storage API). */
#define KEY_FORMAT_VERSION 0u
#define KEY_CHUNK_COUNT 1u
#define KEY_CHUNK_BASE 2u
#define STORAGE_FORMAT_VERSION 1
#define STORE_CHUNK_SIZE 240u /* < PERSIST_DATA_MAX_LENGTH (256) */
#define STORE_MAX_CHUNKS ((PACK_MAX_BYTES + STORE_CHUNK_SIZE - 1) / STORE_CHUNK_SIZE)
#define KEY_THEME_DARK 200u /* theme flag; the larger pack limit pushes
                               chunk keys past 101, so settings live above them */
#define KEY_TEXT_LARGE 201u /* recipe text size (false = small/original) */

/* ------------------------------------------------------------------ */
/* Theme (dark/light)                                                  */
/*                                                                     */
/* The user picks a theme in Settings; every screen draws through the  */
/* th_* helpers below so the setting applies everywhere. Persisted.    */
/* ------------------------------------------------------------------ */

static bool s_theme_dark;

static void theme_load(void) {
  s_theme_dark = persist_exists(KEY_THEME_DARK) &&
                 persist_read_bool(KEY_THEME_DARK);
}

/* Returns true when the theme actually changed. */
static bool theme_set(bool dark) {
  if (s_theme_dark == dark) return false;
  s_theme_dark = dark;
  persist_write_bool(KEY_THEME_DARK, dark);
  return true;
}

static bool s_text_large;

static void text_size_load(void) {
  s_text_large = persist_exists(KEY_TEXT_LARGE) &&
                 persist_read_bool(KEY_TEXT_LARGE);
}

/* Returns true when the text size actually changed. */
static bool text_size_set(bool large) {
  if (s_text_large == large) return false;
  s_text_large = large;
  persist_write_bool(KEY_TEXT_LARGE, large);
  return true;
}

/* One-time key migration: the theme/text flags moved from storage keys
 * 100/101 to 200/201 because the larger pack limit pushes the chunk keys
 * past 101. Carry an existing preference over so it is not lost. */
static void settings_migrate_keys(void) {
  if (!persist_exists(KEY_THEME_DARK) && persist_exists(100)) {
    persist_write_bool(KEY_THEME_DARK, persist_read_bool(100));
  }
  if (!persist_exists(KEY_TEXT_LARGE) && persist_exists(101)) {
    persist_write_bool(KEY_TEXT_LARGE, persist_read_bool(101));
  }
}

/* Recipe text sizes. "Small" is the original recipe-screen size; "Large"
 * steps both the header and the body up one font size. */
static GFont detail_body_font(void) {
  return fonts_get_system_font(s_text_large ? FONT_KEY_GOTHIC_24
                                            : FONT_KEY_GOTHIC_18);
}
static GFont detail_header_font(void) {
  return fonts_get_system_font(s_text_large ? FONT_KEY_GOTHIC_28_BOLD
                                            : FONT_KEY_GOTHIC_24_BOLD);
}

static GColor th_bg(void)     { return s_theme_dark ? GColorBlack : GColorWhite; }
static GColor th_fg(void)     { return s_theme_dark ? GColorWhite : GColorBlack; }
static GColor th_dim(void)    { return s_theme_dark ? GColorLightGray : GColorDarkGray; }
static GColor th_panel(void)  { return s_theme_dark ? GColorDarkGray : GColorLightGray; }
/* Inverted colors for selection/press: swap fg and bg. */
static GColor th_sel_bg(void) { return s_theme_dark ? GColorWhite : GColorBlack; }
static GColor th_sel_fg(void) { return s_theme_dark ? GColorBlack : GColorWhite; }

/* Shared update proc for themed window backgrounds (menus show it
 * through gaps and overscroll). */
static void themed_background_update_proc(Layer *layer, GContext *ctx) {
  graphics_context_set_fill_color(ctx, th_bg());
  graphics_fill_rect(ctx, layer_get_bounds(layer), 0, GCornerNone);
}

/* Themed menu row: menu_cell_basic_draw follows the system theme, which
 * the app cannot control, so rows are drawn here instead. */
static void draw_menu_row(GContext *ctx, const Layer *cell_layer,
                          const char *title, const char *subtitle) {
  GRect r = layer_get_bounds(cell_layer);
  bool sel = menu_cell_layer_is_highlighted(cell_layer);
  graphics_context_set_fill_color(ctx, sel ? th_sel_bg() : th_bg());
  graphics_fill_rect(ctx, r, 0, GCornerNone);

  GColor fg = sel ? th_sel_fg() : th_fg();
  GFont f_title = fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD);
  bool has_sub = subtitle && subtitle[0];
  if (has_sub) {
    graphics_context_set_text_color(ctx, fg);
    graphics_draw_text(ctx, title, f_title,
                       GRect(r.origin.x + 8, r.origin.y + 3, r.size.w - 16, 26),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft,
                       NULL);
    graphics_context_set_text_color(ctx, sel ? th_sel_fg() : th_dim());
    graphics_draw_text(ctx, subtitle,
                       fonts_get_system_font(FONT_KEY_GOTHIC_14),
                       GRect(r.origin.x + 8, r.origin.y + 29, r.size.w - 16,
                             r.size.h - 31),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft,
                       NULL);
  } else {
    graphics_context_set_text_color(ctx, fg);
    graphics_draw_text(ctx, title, f_title,
                       GRect(r.origin.x + 8, r.origin.y + 4, r.size.w - 16,
                             r.size.h - 8),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft,
                       NULL);
  }
}

/* ------------------------------------------------------------------ */
/* State                                                               */
/* ------------------------------------------------------------------ */

/* The committed recipe pack text (NUL-terminated). */
static char s_pack[PACK_MAX_BYTES + 1];
static int s_pack_len;

/* Reassembly scratch for an incoming sync. */
static char s_rx[PACK_MAX_BYTES + 1];
static int s_rx_len;
static int s_rx_expect; /* next chunk index we expect */
static bool s_syncing;

/* Sync session flags. */
static bool s_auto_sync;        /* current sync is the launch-time auto-sync */
static int s_auto_sync_retries; /* auto-sync retries used so far */

/* Recipe index (rebuilt from the pack on load/sync/favorite change). */
static char s_recipe_names[MAX_RECIPES][PACK_NAME_MAX + 1];
static char s_recipe_cats[MAX_RECIPES][PACK_CATEGORY_MAX + 1];
static uint8_t s_recipe_fav[MAX_RECIPES];
static int s_recipe_count;

/* Folders: Favorites first, then categories (alphabetical), then Other.
 * A recipe can belong to two folders (its category + Favorites). */
typedef struct {
  char title[PACK_CATEGORY_MAX + 1];
  uint8_t start; /* index into s_folder_order */
  uint8_t count; /* entries in s_folder_order[start .. start+count) */
} Folder;
#define FOLDER_MAX 66
static Folder s_folders[FOLDER_MAX];
static int s_folder_count;
static uint8_t s_folder_order[MAX_RECIPES * 2];
static int s_folder_order_len;

/* Folder window (created once, reused). The current folder is tracked by
 * TITLE, not index: toggling a favorite rebuilds the folder list and can
 * shift indices (the Favorites folder appears/disappears at position 0). */
static Window *s_folder_window;
static MenuLayer *s_folder_menu;
static Layer *s_folder_bg;
static TextLayer *s_folder_overlay;
static char s_folder_current_title[PACK_CATEGORY_MAX + 1];
static int s_folder_current;

/* Rebuild scratch (static: keep the app-message stack small). */
static uint8_t s_idx_scratch[MAX_RECIPES];
static char s_cat_scratch[MAX_RECIPES][PACK_CATEGORY_MAX + 1];
static int s_cat_scratch_count;

/* Parser scratch and detail-view buffers (static: keep stack use small). */
static char s_line[PACK_LINE_MAX];
static char s_cat_line[PACK_CATEGORY_MAX + 1];
static char s_detail_name[PACK_NAME_MAX + 1];
static char s_detail_text[DETAIL_TEXT_MAX + 1];
static int s_detail_ordinal;

/* List window. */
static Window *s_list_window;
static MenuLayer *s_menu;
static Layer *s_list_bg;
static TextLayer *s_overlay;

/* Status overlay bookkeeping (list and folder windows share one timer). */
static TextLayer *s_overlay_target;

/* Detail window (created once, reused). */
static Window *s_detail_window;
static Layer *s_detail_bg;
static ScrollLayer *s_scroll;
static TextLayer *s_detail_header;
static TextLayer *s_detail_body;

/* Timers. */
static AppTimer *s_sync_timer;
static AppTimer *s_overlay_timer;
static AppTimer *s_retry_timer;
static AppTimer *s_detail_feedback_timer;

/* ------------------------------------------------------------------ */
/* Persistent storage                                                  */
/* ------------------------------------------------------------------ */

static void storage_wipe(void) {
  persist_delete(KEY_FORMAT_VERSION);
  persist_delete(KEY_CHUNK_COUNT);
  for (uint32_t i = 0; i < STORE_MAX_CHUNKS; i++) {
    if (persist_exists(KEY_CHUNK_BASE + i)) {
      persist_delete(KEY_CHUNK_BASE + i);
    }
  }
  s_pack_len = 0;
  s_pack[0] = '\0';
}

static bool storage_save(const char *text, int len) {
  if (len <= 0 || len > PACK_MAX_BYTES) return false;
  int chunks = (len + (int)STORE_CHUNK_SIZE - 1) / (int)STORE_CHUNK_SIZE;
  if (chunks > (int)STORE_MAX_CHUNKS) return false;

  if (persist_write_int(KEY_FORMAT_VERSION, STORAGE_FORMAT_VERSION) < 0) {
    return false;
  }
  for (int i = 0; i < chunks; i++) {
    int off = i * (int)STORE_CHUNK_SIZE;
    int n = len - off;
    if (n > (int)STORE_CHUNK_SIZE) n = (int)STORE_CHUNK_SIZE;
    if (persist_write_data(KEY_CHUNK_BASE + (uint32_t)i, text + off, (size_t)n) <= 0) {
      return false;
    }
  }
  if (persist_write_int(KEY_CHUNK_COUNT, chunks) < 0) return false;

  /* Drop chunks left over from a previously larger pack. */
  for (int i = chunks; i < (int)STORE_MAX_CHUNKS; i++) {
    if (persist_exists(KEY_CHUNK_BASE + (uint32_t)i)) {
      persist_delete(KEY_CHUNK_BASE + (uint32_t)i);
    }
  }
  return true;
}

static bool storage_load(void) {
  if (!persist_exists(KEY_FORMAT_VERSION) ||
      persist_read_int(KEY_FORMAT_VERSION) != STORAGE_FORMAT_VERSION) {
    storage_wipe();
    return false;
  }
  if (!persist_exists(KEY_CHUNK_COUNT)) {
    storage_wipe();
    return false;
  }
  int chunks = persist_read_int(KEY_CHUNK_COUNT);
  if (chunks <= 0 || chunks > (int)STORE_MAX_CHUNKS) {
    storage_wipe();
    return false;
  }

  int len = 0;
  for (int i = 0; i < chunks; i++) {
    if (!persist_exists(KEY_CHUNK_BASE + (uint32_t)i)) {
      storage_wipe();
      return false;
    }
    int n = persist_read_data(KEY_CHUNK_BASE + (uint32_t)i, s_pack + len,
                              STORE_CHUNK_SIZE);
    if (n <= 0) {
      storage_wipe();
      return false;
    }
    len += n;
    if (len > PACK_MAX_BYTES) {
      storage_wipe();
      return false;
    }
  }
  s_pack[len] = '\0';
  s_pack_len = len;

  if (pack_count_recipes(s_pack, s_line, sizeof(s_line)) <= 0) {
    APP_LOG(APP_LOG_LEVEL_WARNING, "stored pack failed validation; wiping");
    storage_wipe();
    return false;
  }
  return true;
}

/* ------------------------------------------------------------------ */
/* Recipe index + folders                                              */
/* ------------------------------------------------------------------ */

/* Case-insensitive string compare (strcasecmp is not guaranteed here). */
static int ci_cmp(const char *a, const char *b) {
  while (*a && *b) {
    char ca = *a, cb = *b;
    if (ca >= 'A' && ca <= 'Z') ca = (char)(ca - 'A' + 'a');
    if (cb >= 'A' && cb <= 'Z') cb = (char)(cb - 'A' + 'a');
    if (ca != cb) return ca < cb ? -1 : 1;
    a++;
    b++;
  }
  if (!*a && !*b) return 0;
  return *a ? 1 : -1;
}

/* Case-insensitive substring search. */
static bool ci_contains(const char *haystack, const char *needle) {
  if (!*needle) return true;
  size_t nlen = strlen(needle);
  for (const char *h = haystack; *h; h++) {
    size_t i = 0;
    while (i < nlen && h[i] &&
           ((h[i] >= 'A' && h[i] <= 'Z') ? (char)(h[i] + 32) : h[i]) ==
               ((needle[i] >= 'A' && needle[i] <= 'Z')
                    ? (char)(needle[i] + 32)
                    : needle[i])) {
      i++;
    }
    if (i == nlen) return true;
  }
  return false;
}

/* Insertion-sort recipe ordinals by (case-insensitive) name. */
static void sort_indices_by_name(uint8_t *idx, int count) {
  for (int i = 1; i < count; i++) {
    uint8_t key = idx[i];
    int j = i - 1;
    while (j >= 0 &&
           ci_cmp(s_recipe_names[idx[j]], s_recipe_names[key]) > 0) {
      idx[j + 1] = idx[j];
      j--;
    }
    idx[j + 1] = key;
  }
}

typedef struct {
  int count;
} RecipeCollectCtx;

static void collect_recipe_cb(const char *name, const char *category,
                              bool favorite, void *ctx) {
  RecipeCollectCtx *c = (RecipeCollectCtx *)ctx;
  int i = c->count;
  if (i >= MAX_RECIPES) return;
  strncpy(s_recipe_names[i], name, PACK_NAME_MAX);
  s_recipe_names[i][PACK_NAME_MAX] = '\0';
  strncpy(s_recipe_cats[i], category ? category : "", PACK_CATEGORY_MAX);
  s_recipe_cats[i][PACK_CATEGORY_MAX] = '\0';
  s_recipe_fav[i] = favorite ? 1 : 0;
  c->count++;
}

static void emit_folder(const char *title, const uint8_t *idx, int count) {
  int available = (int)sizeof(s_folder_order) - s_folder_order_len;
  if (count > available) count = available;
  if (count <= 0 || s_folder_count >= FOLDER_MAX) return;
  Folder *f = &s_folders[s_folder_count];
  strncpy(f->title, title, PACK_CATEGORY_MAX);
  f->title[PACK_CATEGORY_MAX] = '\0';
  f->start = (uint8_t)s_folder_order_len;
  for (int i = 0; i < count; i++) {
    s_folder_order[s_folder_order_len++] = idx[i];
  }
  f->count = (uint8_t)count;
  s_folder_count++;
}

/* Favorites first, then categories (alphabetical), then "Other". */
static void build_folders(void) {
  s_folder_count = 0;
  s_folder_order_len = 0;

  /* Favorites folder, when any recipe is favorited. */
  int n = 0;
  for (int i = 0; i < s_recipe_count && n < MAX_RECIPES; i++) {
    if (s_recipe_fav[i]) s_idx_scratch[n++] = (uint8_t)i;
  }
  if (n > 0) {
    sort_indices_by_name(s_idx_scratch, n);
    emit_folder("Favorites", s_idx_scratch, n);
  }

  /* Distinct non-empty categories, sorted case-insensitively. */
  s_cat_scratch_count = 0;
  for (int i = 0; i < s_recipe_count; i++) {
    if (s_recipe_cats[i][0] == '\0') continue;
    bool seen = false;
    for (int c = 0; c < s_cat_scratch_count; c++) {
      if (ci_cmp(s_cat_scratch[c], s_recipe_cats[i]) == 0) {
        seen = true;
        break;
      }
    }
    if (!seen && s_cat_scratch_count < MAX_RECIPES) {
      strncpy(s_cat_scratch[s_cat_scratch_count], s_recipe_cats[i],
              PACK_CATEGORY_MAX);
      s_cat_scratch[s_cat_scratch_count][PACK_CATEGORY_MAX] = '\0';
      s_cat_scratch_count++;
    }
  }
  for (int i = 1; i < s_cat_scratch_count; i++) {
    char key[PACK_CATEGORY_MAX + 1];
    strcpy(key, s_cat_scratch[i]);
    int j = i - 1;
    while (j >= 0 && ci_cmp(s_cat_scratch[j], key) > 0) {
      strcpy(s_cat_scratch[j + 1], s_cat_scratch[j]);
      j--;
    }
    strcpy(s_cat_scratch[j + 1], key);
  }

  for (int c = 0; c < s_cat_scratch_count; c++) {
    n = 0;
    for (int i = 0; i < s_recipe_count && n < MAX_RECIPES; i++) {
      if (ci_cmp(s_recipe_cats[i], s_cat_scratch[c]) == 0) {
        s_idx_scratch[n++] = (uint8_t)i;
      }
    }
    if (n > 0) {
      sort_indices_by_name(s_idx_scratch, n);
      emit_folder(s_cat_scratch[c], s_idx_scratch, n);
    }
  }

  /* Uncategorized recipes. */
  n = 0;
  for (int i = 0; i < s_recipe_count && n < MAX_RECIPES; i++) {
    if (s_recipe_cats[i][0] == '\0') s_idx_scratch[n++] = (uint8_t)i;
  }
  if (n > 0) {
    sort_indices_by_name(s_idx_scratch, n);
    emit_folder("Other", s_idx_scratch, n);
  }
}

static void rebuild_menu_index(void) {
  RecipeCollectCtx ctx = {.count = 0};
  PackHandlers handlers = {
      .recipe = collect_recipe_cb,
      .ingredient = NULL,
      .step = NULL,
  };
  pack_parse(s_pack, s_line, sizeof(s_line), &handlers, &ctx, s_cat_line);
  s_recipe_count = ctx.count;
  build_folders();
}

/* Resolve the folder currently shown in the folder window, by title
 * (indices shift when the Favorites folder appears/disappears). */
static int find_folder_by_title(void) {
  for (int i = 0; i < s_folder_count; i++) {
    if (strcmp(s_folders[i].title, s_folder_current_title) == 0) {
      return i;
    }
  }
  return -1;
}

/* "12 recipes" / "1 recipe" without sprintf (this SDK bans it). */
static const char *folder_subtitle(const Folder *f) {
  static char buf[20];
  int n = f->count;
  int t = 0;
  char digits[4];
  while (n > 0 && t < (int)sizeof(digits)) {
    digits[t++] = (char)('0' + (n % 10));
    n /= 10;
  }
  int i = 0;
  while (t > 0) buf[i++] = digits[--t];
  strcpy(buf + i, f->count == 1 ? " recipe" : " recipes");
  return buf;
}

/* ------------------------------------------------------------------ */
/* Status overlays (list and folder windows share the timer)           */
/* ------------------------------------------------------------------ */

static void overlay_hide_all(void) {
  if (s_overlay) {
    layer_set_hidden(text_layer_get_layer(s_overlay), true);
  }
  if (s_folder_overlay) {
    layer_set_hidden(text_layer_get_layer(s_folder_overlay), true);
  }
  s_overlay_target = NULL;
}

static void overlay_show(TextLayer *layer, const char *text) {
  if (!layer) return;
  overlay_hide_all();
  s_overlay_target = layer;
  text_layer_set_text(layer, text); /* static literals only */
  layer_set_hidden(text_layer_get_layer(layer), false);
}

/* Persistent overlay (sync progress); no auto-hide. */
static void set_overlay(const char *text) {
  if (!text) {
    overlay_hide_all();
    return;
  }
  overlay_show(s_overlay, text);
}

static void overlay_hide_cb(void *context) {
  s_overlay_timer = NULL;
  overlay_hide_all();
}

static void show_overlay_temporary_on(TextLayer *layer, const char *text) {
  overlay_show(layer, text);
  if (s_overlay_timer) app_timer_cancel(s_overlay_timer);
  s_overlay_timer = app_timer_register(OVERLAY_HIDE_MS, overlay_hide_cb, NULL);
}

static void show_overlay_temporary(const char *text) {
  show_overlay_temporary_on(s_overlay, text);
}

/* ------------------------------------------------------------------ */
/* Sync (AppMessage with the phone)                                    */
/* ------------------------------------------------------------------ */

static void reset_rx(void) {
  s_rx_len = 0;
  s_rx_expect = 0;
}

static void stop_sync_timer(void) {
  if (s_sync_timer) {
    app_timer_cancel(s_sync_timer);
    s_sync_timer = NULL;
  }
}

static void cancel_retry_timer(void) {
  if (s_retry_timer) {
    app_timer_cancel(s_retry_timer);
    s_retry_timer = NULL;
  }
}

static void sync_failed(const char *message) {
  stop_sync_timer();
  cancel_retry_timer();
  s_syncing = false;
  s_auto_sync = false;
  reset_rx();
  show_overlay_temporary(message);
  APP_LOG(APP_LOG_LEVEL_WARNING, "sync failed: %s", message);
}

static void send_sync_request(void);
static void handle_sync_failure(const char *message);
static void sync_timeout_cb(void *context);

static void auto_sync_retry_cb(void *context) {
  s_retry_timer = NULL;
  APP_LOG(APP_LOG_LEVEL_INFO, "auto-sync retry %d/%d", s_auto_sync_retries,
          AUTO_SYNC_MAX_RETRIES);
  s_syncing = true;
  send_sync_request();
}

static void schedule_auto_retry(void) {
  s_auto_sync_retries++;
  s_syncing = false;
  reset_rx();
  set_overlay("Loading recipes...");
  s_retry_timer = app_timer_register(AUTO_SYNC_RETRY_MS, auto_sync_retry_cb,
                                     NULL);
}

/*
 * Failure path for a sync. The launch-time auto-sync retries a couple of
 * times (the phone's JS environment can need a moment after a fresh
 * launch); manual syncs just report the error.
 */
static void handle_sync_failure(const char *message) {
  if (s_auto_sync && s_auto_sync_retries < AUTO_SYNC_MAX_RETRIES) {
    APP_LOG(APP_LOG_LEVEL_INFO, "sync failed (%s); auto-retry %d/%d", message,
            s_auto_sync_retries + 1, AUTO_SYNC_MAX_RETRIES);
    schedule_auto_retry();
    return;
  }
  sync_failed(message);
}

static void send_sync_request(void) {
  DictionaryIterator *iter = NULL;
  AppMessageResult result = app_message_outbox_begin(&iter);
  if (result != APP_MSG_OK || !iter) {
    APP_LOG(APP_LOG_LEVEL_WARNING, "outbox_begin failed: %d", (int)result);
    handle_sync_failure("Phone not reachable");
    return;
  }
  DictionaryResult wr = dict_write_int32(iter, MESSAGE_KEY_RequestRecipes, 1);
  if (wr != DICT_OK) {
    APP_LOG(APP_LOG_LEVEL_WARNING, "dict_write failed: %d", (int)wr);
    handle_sync_failure("Phone not reachable");
    return;
  }
  result = app_message_outbox_send();
  if (result != APP_MSG_OK) {
    APP_LOG(APP_LOG_LEVEL_WARNING, "outbox_send failed: %d", (int)result);
    handle_sync_failure("Send failed - try again");
    return;
  }
  s_sync_timer = app_timer_register(SYNC_TIMEOUT_MS, sync_timeout_cb, NULL);
}

static void sync_timeout_cb(void *context) {
  s_sync_timer = NULL;
  if (s_syncing) {
    handle_sync_failure("No response from phone");
  }
}

static void finish_sync(void) {
  stop_sync_timer();
  cancel_retry_timer();
  s_auto_sync = false;

  s_rx[s_rx_len] = '\0';
  int count = pack_count_recipes(s_rx, s_line, sizeof(s_line));
  if (count < 0) {
    sync_failed("Received a corrupt pack");
    return;
  }
  if (count == 0) {
    sync_failed("Received an empty pack");
    return;
  }
  if (count > MAX_RECIPES) {
    sync_failed("Too many recipes (max 64)");
    return;
  }
  if (!storage_save(s_rx, s_rx_len)) {
    sync_failed("Could not save recipes");
    return;
  }

  /* Commit the new pack. */
  memcpy(s_pack, s_rx, (size_t)s_rx_len);
  s_pack[s_rx_len] = '\0';
  s_pack_len = s_rx_len;
  rebuild_menu_index();

  s_syncing = false;
  reset_rx();
  set_overlay(NULL);
  if (s_menu) menu_layer_reload_data(s_menu);
  if (s_folder_menu) menu_layer_reload_data(s_folder_menu);
  vibes_short_pulse();
  APP_LOG(APP_LOG_LEVEL_INFO, "synced %d recipes (%d bytes)", count, s_pack_len);
}

static void start_sync(const char *busy_text, bool is_auto) {
  if (s_syncing) return;
  cancel_retry_timer();
  s_syncing = true;
  s_auto_sync = is_auto;
  if (is_auto) s_auto_sync_retries = 0;
  reset_rx();
  set_overlay(busy_text);
  send_sync_request();
}

/* ------------------------------------------------------------------ */
/* Favorites                                                           */
/* ------------------------------------------------------------------ */

/* Tell the phone about a favorite change so its copy of the pack stays
 * in sync (best effort; the next full sync reconciles anything missed). */
static void notify_favorite(const char *name, bool on) {
  if (s_syncing) return;
  DictionaryIterator *iter = NULL;
  if (app_message_outbox_begin(&iter) != APP_MSG_OK || !iter) return;
  dict_write_int32(iter, MESSAGE_KEY_FavoriteChanged, 1);
  dict_write_cstring(iter, MESSAGE_KEY_FavName, name);
  dict_write_int32(iter, MESSAGE_KEY_FavOn, on ? 1 : 0);
  app_message_outbox_send();
}

/*
 * Toggle a recipe's favorite via in-place pack text surgery (see
 * pack_toggle_favorite), then persist and refresh. Works on a scratch
 * copy first so a failed surgery never corrupts the committed pack.
 * Returns 1 (now favorited), 0 (no longer), or -1 (failed).
 */
static int toggle_favorite(int ordinal) {
  if (ordinal < 0 || ordinal >= s_recipe_count) return -1;
  if (s_syncing) return -1;
  if (s_pack_len + 2 > PACK_MAX_BYTES) return -1;

  memcpy(s_rx, s_pack, (size_t)s_pack_len + 1);
  int rx_len = s_pack_len;
  int result = pack_toggle_favorite(s_rx, &rx_len, ordinal);
  if (result < 0 ||
      pack_count_recipes(s_rx, s_line, sizeof(s_line)) < 0) {
    return -1;
  }

  char name[PACK_NAME_MAX + 1];
  strncpy(name, s_recipe_names[ordinal], PACK_NAME_MAX);
  name[PACK_NAME_MAX] = '\0';

  memcpy(s_pack, s_rx, (size_t)rx_len + 1);
  s_pack_len = rx_len;
  if (!storage_save(s_pack, s_pack_len)) return -1;

  rebuild_menu_index();
  if (s_menu) menu_layer_reload_data(s_menu);

  /* Keep the folder window consistent: the folder list rebuilds around
   * it (the Favorites folder appears/disappears at position 0). */
  if (s_folder_window && window_stack_contains_window(s_folder_window)) {
    int fi = find_folder_by_title();
    if (fi < 0) {
      window_stack_pop(true); /* the folder just vanished */
    } else {
      s_folder_current = fi;
      if (s_folder_menu) menu_layer_reload_data(s_folder_menu);
    }
  }

  notify_favorite(name, result == 1);
  APP_LOG(APP_LOG_LEVEL_INFO, "%s favorite: %s",
          result == 1 ? "Added" : "Removed", name);
  return result;
}

/* ------------------------------------------------------------------ */
/* AppMessage                                                          */
/* ------------------------------------------------------------------ */

static void inbox_received(DictionaryIterator *iter, void *context) {
  Tuple *t_end = dict_find(iter, MESSAGE_KEY_PackEnd);
  if (t_end) {
    if (s_syncing) {
      finish_sync();
    } else {
      APP_LOG(APP_LOG_LEVEL_WARNING, "PackEnd without an active sync");
    }
    return;
  }

  Tuple *t_index = dict_find(iter, MESSAGE_KEY_PackIndex);
  Tuple *t_data = dict_find(iter, MESSAGE_KEY_PackData);
  if (!t_index || !t_data) {
    return; /* unrelated message */
  }
  if (!s_syncing) {
    APP_LOG(APP_LOG_LEVEL_WARNING, "chunk without an active sync; ignoring");
    return;
  }

  int32_t idx;
  if (t_index->type == TUPLE_INT) {
    idx = t_index->value[0].int32;
  } else if (t_index->type == TUPLE_UINT) {
    idx = (int32_t)t_index->value[0].uint32;
  } else {
    APP_LOG(APP_LOG_LEVEL_WARNING, "PackIndex has bad type %d", (int)t_index->type);
    sync_failed("Sync failed (bad data)");
    return;
  }

  const char *data = (const char *)t_data->value; /* NUL-terminated by contract */
  size_t dlen = strlen(data);

  if (idx != s_rx_expect) {
    APP_LOG(APP_LOG_LEVEL_WARNING, "chunk gap: expected %d, got %d",
            s_rx_expect, (int)idx);
    sync_failed("Sync interrupted - try again");
    return;
  }
  if ((size_t)s_rx_len + dlen > PACK_MAX_BYTES) {
    APP_LOG(APP_LOG_LEVEL_WARNING, "pack exceeds %d bytes", PACK_MAX_BYTES);
    sync_failed("Recipe pack too large");
    return;
  }

  memcpy(s_rx + s_rx_len, data, dlen);
  s_rx_len += (int)dlen;
  s_rx_expect = idx + 1;
}

static void inbox_dropped_cb(AppMessageResult reason, void *context) {
  APP_LOG(APP_LOG_LEVEL_WARNING, "inbox dropped: %d", (int)reason);
  /* A dropped chunk shows up as an index gap and fails the sync. */
}

static void outbox_failed_cb(DictionaryIterator *iterator, AppMessageResult reason,
                             void *context) {
  APP_LOG(APP_LOG_LEVEL_WARNING, "outbox failed: %d", (int)reason);
  if (s_syncing) {
    handle_sync_failure("Phone not reachable");
  }
}

/* ------------------------------------------------------------------ */
/* Detail window                                                       */
/* ------------------------------------------------------------------ */

static void detail_background_update_proc(Layer *layer, GContext *ctx) {
  graphics_context_set_fill_color(ctx, th_bg());
  graphics_fill_rect(ctx, layer_get_bounds(layer), 0, GCornerNone);
}

typedef struct {
  int target; /* 0-based recipe ordinal to collect */
  int seen;   /* recipes seen so far (1-based after increment) */
  bool found;
  bool steps_header_added;
  int step_no;
} DetailCtx;

static void detail_append(const char *src) {
  int len = (int)strlen(s_detail_text);
  int space = DETAIL_TEXT_MAX - len;
  if (space <= 0) return;
  int n = (int)strlen(src);
  if (n > space) n = space;
  memcpy(s_detail_text + len, src, (size_t)n);
  s_detail_text[len + n] = '\0';
}

/* Append a non-negative integer (this SDK bans sprintf/vsnprintf). */
static void detail_append_int(int value) {
  char digits[8];
  int n = 0;
  if (value <= 0) {
    digits[n++] = '0';
  } else {
    while (value > 0 && n < (int)sizeof(digits)) {
      digits[n++] = (char)('0' + (value % 10));
      value /= 10;
    }
  }
  for (int i = 0; i < n / 2; i++) {
    char t = digits[i];
    digits[i] = digits[n - 1 - i];
    digits[n - 1 - i] = t;
  }
  digits[n] = '\0';
  detail_append(digits);
}

static void detail_recipe_cb(const char *name, const char *category,
                             bool favorite, void *ctx) {
  (void)category;
  (void)favorite;
  DetailCtx *d = (DetailCtx *)ctx;
  d->seen++;
  d->steps_header_added = false;
  d->step_no = 0;
  if (d->seen == d->target + 1) {
    d->found = true;
    strncpy(s_detail_name, name, PACK_NAME_MAX);
    s_detail_name[PACK_NAME_MAX] = '\0';
    s_detail_text[0] = '\0';
    detail_append("INGREDIENTS\n");
  }
}

static void detail_ingredient_cb(const char *text, void *ctx) {
  DetailCtx *d = (DetailCtx *)ctx;
  if (!d->found || d->seen != d->target + 1) return;
  detail_append("- ");
  detail_append(text);
  detail_append("\n");
}

static void detail_step_cb(const char *text, void *ctx) {
  DetailCtx *d = (DetailCtx *)ctx;
  if (!d->found || d->seen != d->target + 1) return;
  if (!d->steps_header_added) {
    detail_append("\nINSTRUCTIONS\n");
    d->steps_header_added = true;
  }
  d->step_no++;
  detail_append_int(d->step_no);
  detail_append(". ");
  detail_append(text);
  detail_append("\n");
}

static bool build_detail(int recipe_ordinal) {
  DetailCtx d = {
      .target = recipe_ordinal,
      .seen = 0,
      .found = false,
      .steps_header_added = false,
      .step_no = 0,
  };
  PackHandlers handlers = {
      .recipe = detail_recipe_cb,
      .ingredient = detail_ingredient_cb,
      .step = detail_step_cb,
  };
  if (!pack_parse(s_pack, s_line, sizeof(s_line), &handlers, &d,
                  s_cat_line)) {
    return false;
  }
  return d.found;
}

static void detail_apply_content(void) {
  if (!s_detail_header || !s_scroll || !s_detail_body || !s_detail_window) {
    return;
  }
  /* Re-apply theme colors on every appear (the theme may have changed
   * in Settings while this window was hidden). */
  text_layer_set_text_color(s_detail_header, th_fg());
  text_layer_set_text_color(s_detail_body, th_fg());
  if (s_detail_bg) layer_mark_dirty(s_detail_bg);
  /* Re-apply the text size (it may have changed in Settings or via a
   * double-tap while this window was hidden). */
  text_layer_set_font(s_detail_header, detail_header_font());
  text_layer_set_font(s_detail_body, detail_body_font());
  text_layer_set_text(s_detail_header, s_detail_name); /* static buffer */

  GRect bounds = layer_get_bounds(window_get_root_layer(s_detail_window));
  const int text_w = bounds.size.w - 16;
  GFont body_font = detail_body_font();
  /* Measure the wrapped height: constrain the width, leave the height
   * effectively unbounded (GSize fields are int16). */
  GSize content = graphics_text_layout_get_content_size_with_attributes(
      s_detail_text, body_font, GRect(0, 0, text_w, 30000),
      GTextOverflowModeWordWrap, GTextAlignmentLeft, NULL);
  const int content_h = content.h + 16;

  scroll_layer_set_content_size(s_scroll, GSize(bounds.size.w, content_h));
  text_layer_set_size(s_detail_body, GSize(text_w, content_h));
  text_layer_set_text(s_detail_body, s_detail_text); /* static buffer */
  scroll_layer_set_content_offset(s_scroll, GPoint(0, 0), false);
}

static void detail_window_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(root);

  const int header_h = 32;

  /* Opaque themed background first: layer defaults vary by platform. */
  s_detail_bg = layer_create(bounds);
  if (s_detail_bg) {
    layer_set_update_proc(s_detail_bg, detail_background_update_proc);
    layer_add_child(root, s_detail_bg);
  }

  /* Layers are created once and reused across visits; content is
   * (re)applied by detail_apply_content() on every appear. */
  s_detail_header = text_layer_create(GRect(0, 0, bounds.size.w, header_h));
  if (s_detail_header) {
    text_layer_set_background_color(s_detail_header, GColorClear);
    text_layer_set_text_color(s_detail_header, GColorWhite);
    text_layer_set_font(s_detail_header, fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD));
    layer_add_child(root, text_layer_get_layer(s_detail_header));
  }

  const int body_top = header_h;
  s_scroll = scroll_layer_create(
      GRect(0, body_top, bounds.size.w, bounds.size.h - body_top));
  if (!s_scroll) return;
  layer_add_child(root, scroll_layer_get_layer(s_scroll));

  const int text_w = bounds.size.w - 16;
  s_detail_body = text_layer_create(GRect(8, 0, text_w, 64));
  if (s_detail_body) {
    text_layer_set_background_color(s_detail_body, GColorClear);
    text_layer_set_text_color(s_detail_body, GColorWhite);
    text_layer_set_font(s_detail_body, fonts_get_system_font(FONT_KEY_GOTHIC_18));
    scroll_layer_add_child(s_scroll, text_layer_get_layer(s_detail_body));
  }

  detail_apply_content();
}

/* Double-tap on an open recipe toggles the text size - a quick reading
 * adjustment. It is observed passively (touchdown timestamps only), so a
 * scroll (one touchdown + drag) never registers as a tap and the
 * ScrollLayer keeps working as before. */
static bool s_detail_pending_tap;
static AppTimer *s_detail_tap_timer;

static void detail_tap_timeout_cb(void *context) {
  s_detail_pending_tap = false;
  s_detail_tap_timer = NULL;
}

static void detail_touch_cb(const TouchEvent *e, void *context) {
  if (e->type != TouchEvent_Touchdown) return;
  if (s_detail_pending_tap) {
    if (s_detail_tap_timer) {
      app_timer_cancel(s_detail_tap_timer);
      s_detail_tap_timer = NULL;
    }
    s_detail_pending_tap = false;
    if (text_size_set(!s_text_large)) {
      vibes_short_pulse();
      detail_apply_content(); /* re-render at the new size */
    }
  } else {
    s_detail_pending_tap = true;
    s_detail_tap_timer = app_timer_register(400, detail_tap_timeout_cb, NULL);
  }
}

static void detail_window_appear(Window *window) {
  /* Refresh for the recipe selected before this push; reset scrolling. */
  detail_apply_content();
  s_detail_pending_tap = false;
  touch_service_subscribe(detail_touch_cb, NULL);
}

static void detail_window_disappear(Window *window) {
  touch_service_unsubscribe();
  if (s_detail_tap_timer) {
    app_timer_cancel(s_detail_tap_timer);
    s_detail_tap_timer = NULL;
  }
  s_detail_pending_tap = false;
}

static void detail_window_unload(Window *window) {
  /* The window is being deinited (app exit): free the layers. */
  if (s_detail_bg) {
    layer_destroy(s_detail_bg);
    s_detail_bg = NULL;
  }
  if (s_detail_body) {
    text_layer_destroy(s_detail_body);
    s_detail_body = NULL;
  }
  if (s_scroll) {
    scroll_layer_destroy(s_scroll);
    s_scroll = NULL;
  }
  if (s_detail_header) {
    text_layer_destroy(s_detail_header);
    s_detail_header = NULL;
  }
}

static void detail_back_cb(ClickRecognizerRef recognizer, void *context) {
  window_stack_pop(true);
}

static void detail_scroll_by(int dy) {
  if (!s_scroll) return;
  GPoint offset = scroll_layer_get_content_offset(s_scroll);
  scroll_layer_set_content_offset(s_scroll, GPoint(offset.x, offset.y + dy), true);
}

static void detail_up_cb(ClickRecognizerRef recognizer, void *context) {
  /* ScrollLayer: scrolling up increments .y, down decrements it. */
  detail_scroll_by(48);
}

static void detail_down_cb(ClickRecognizerRef recognizer, void *context) {
  detail_scroll_by(-48);
}

/* Temporary header feedback when toggling a favorite from the detail
 * view (the list overlay would be hidden behind this window). */
static void detail_feedback_restore_cb(void *context) {
  s_detail_feedback_timer = NULL;
  if (s_detail_header) text_layer_set_text(s_detail_header, s_detail_name);
}

static void detail_show_feedback(const char *message) {
  if (!s_detail_header) return;
  text_layer_set_text(s_detail_header, message); /* static literal */
  if (s_detail_feedback_timer) app_timer_cancel(s_detail_feedback_timer);
  s_detail_feedback_timer =
      app_timer_register(1600, detail_feedback_restore_cb, NULL);
}

static void detail_favorite_long_cb(ClickRecognizerRef recognizer,
                                    void *context) {
  int result = toggle_favorite(s_detail_ordinal);
  if (result == 1) {
    detail_show_feedback("Favorited!");
    vibes_short_pulse();
  } else if (result == 0) {
    detail_show_feedback("Removed");
  } else {
    detail_show_feedback("Update failed");
  }
}

static void detail_click_config(void *context) {
  window_single_click_subscribe(BUTTON_ID_BACK, detail_back_cb);
  window_single_click_subscribe(BUTTON_ID_SELECT, detail_back_cb);
  window_single_click_subscribe(BUTTON_ID_UP, detail_up_cb);
  window_single_click_subscribe(BUTTON_ID_DOWN, detail_down_cb);
  /* Long-press SELECT (system default ~500 ms) toggles the favorite. */
  window_long_click_subscribe(BUTTON_ID_SELECT, 0, detail_favorite_long_cb,
                              NULL);
}

static void open_detail(int recipe_ordinal) {
  if (!build_detail(recipe_ordinal)) {
    APP_LOG(APP_LOG_LEVEL_WARNING, "recipe %d not found", recipe_ordinal);
    return;
  }
  s_detail_ordinal = recipe_ordinal;
  /* The detail window is created once and reused; its layers are rebuilt
   * per visit by detail_apply_content() (see the appear handler). */
  if (!s_detail_window) {
    s_detail_window = window_create();
    if (!s_detail_window) return;
    window_set_click_config_provider(s_detail_window, detail_click_config);
    window_set_window_handlers(s_detail_window, (WindowHandlers){
                                                    .load = detail_window_load,
                                                    .appear = detail_window_appear,
                                                    .disappear =
                                                        detail_window_disappear,
                                                    .unload = detail_window_unload,
                                                });
  }
  window_stack_push(s_detail_window, true);
}

/* ------------------------------------------------------------------ */
/* Folder window                                                       */
/* ------------------------------------------------------------------ */

static void draw_title_bar(GContext *ctx, const Layer *cell_layer,
                           const char *title) {
  GRect bounds = layer_get_bounds(cell_layer);
  graphics_context_set_fill_color(ctx, th_panel());
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);
  graphics_context_set_text_color(ctx, th_fg());
  graphics_draw_text(ctx, title,
                     fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD), bounds,
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft,
                     NULL);
}

static uint16_t folder_menu_get_num_sections(MenuLayer *menu, void *data) {
  (void)menu;
  (void)data;
  return 1;
}

static uint16_t folder_menu_get_num_rows(MenuLayer *menu,
                                         uint16_t section_index, void *data) {
  (void)menu;
  (void)section_index;
  (void)data;
  if (s_folder_current < 0 || s_folder_current >= s_folder_count) return 0;
  return s_folders[s_folder_current].count;
}

static int16_t folder_menu_get_header_height(MenuLayer *menu,
                                             uint16_t section_index,
                                             void *data) {
  (void)menu;
  (void)section_index;
  (void)data;
  return MENU_HEADER_HEIGHT;
}

static void folder_menu_draw_header(GContext *ctx, const Layer *cell_layer,
                                    uint16_t section_index, void *data) {
  (void)section_index;
  (void)data;
  const char *title =
      (s_folder_current >= 0 && s_folder_current < s_folder_count)
          ? s_folders[s_folder_current].title
          : "";
  draw_title_bar(ctx, cell_layer, title);
}

static void folder_menu_draw_row(GContext *ctx, const Layer *cell_layer,
                                 MenuIndex *cell_index, void *data) {
  if (s_folder_current < 0 || s_folder_current >= s_folder_count) return;
  const Folder *f = &s_folders[s_folder_current];
  if (cell_index->row >= f->count) return;
  uint8_t ordinal = s_folder_order[f->start + cell_index->row];
  draw_menu_row(ctx, cell_layer, s_recipe_names[ordinal], NULL);
}

static void folder_menu_select_click(MenuLayer *menu, MenuIndex *cell_index,
                                     void *data) {
  if (s_folder_current < 0 || s_folder_current >= s_folder_count) return;
  const Folder *f = &s_folders[s_folder_current];
  if (cell_index->row >= f->count) return;
  open_detail((int)s_folder_order[f->start + cell_index->row]);
}

static void folder_menu_select_long_click(MenuLayer *menu,
                                          MenuIndex *cell_index, void *data) {
  if (s_folder_current < 0 || s_folder_current >= s_folder_count) return;
  const Folder *f = &s_folders[s_folder_current];
  if (cell_index->row >= f->count) return;
  uint8_t ordinal = s_folder_order[f->start + cell_index->row];

  int result = toggle_favorite((int)ordinal);
  if (result == 1) {
    show_overlay_temporary_on(s_folder_overlay, "Added to favorites");
    vibes_short_pulse();
  } else if (result == 0) {
    show_overlay_temporary_on(s_folder_overlay, "Removed from favorites");
  } else {
    show_overlay_temporary_on(s_folder_overlay, "Could not update favorite");
  }
}

static void folder_window_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(root);

  /* Themed background behind the menu (shows through gaps/overscroll). */
  s_folder_bg = layer_create(bounds);
  if (s_folder_bg) {
    layer_set_update_proc(s_folder_bg, themed_background_update_proc);
    layer_add_child(root, s_folder_bg);
  }

  s_folder_menu = menu_layer_create(bounds);
  if (s_folder_menu) {
    MenuLayerCallbacks callbacks = {
        .get_num_sections = folder_menu_get_num_sections,
        .get_num_rows = folder_menu_get_num_rows,
        .get_header_height = folder_menu_get_header_height,
        .draw_header = folder_menu_draw_header,
        .draw_row = folder_menu_draw_row,
        .select_click = folder_menu_select_click,
        .select_long_click = folder_menu_select_long_click,
    };
    menu_layer_set_callbacks(s_folder_menu, NULL, callbacks);
    menu_layer_set_click_config_onto_window(s_folder_menu, window);
    layer_add_child(root, menu_layer_get_layer(s_folder_menu));
  }

  s_folder_overlay = text_layer_create(
      GRect(8, bounds.size.h / 2 - 22, bounds.size.w - 16, 44));
  if (s_folder_overlay) {
    text_layer_set_background_color(s_folder_overlay, GColorBlack);
    text_layer_set_text_color(s_folder_overlay, GColorWhite);
    text_layer_set_text_alignment(s_folder_overlay, GTextAlignmentCenter);
    text_layer_set_font(s_folder_overlay, fonts_get_system_font(FONT_KEY_GOTHIC_18));
    layer_set_hidden(text_layer_get_layer(s_folder_overlay), true);
    layer_add_child(root, text_layer_get_layer(s_folder_overlay));
  }
}

static void folder_window_appear(Window *window) {
  if (s_folder_bg) layer_mark_dirty(s_folder_bg);
  if (s_folder_overlay) {
    text_layer_set_background_color(s_folder_overlay, th_sel_bg());
    text_layer_set_text_color(s_folder_overlay, th_sel_fg());
  }
  if (s_folder_menu) menu_layer_reload_data(s_folder_menu);
}

static void folder_window_unload(Window *window) {
  if (s_folder_bg) {
    layer_destroy(s_folder_bg);
    s_folder_bg = NULL;
  }
  if (s_folder_overlay) {
    text_layer_destroy(s_folder_overlay);
    s_folder_overlay = NULL;
  }
  if (s_folder_menu) {
    menu_layer_destroy(s_folder_menu);
    s_folder_menu = NULL;
  }
}

static void open_folder(int folder_index) {
  if (folder_index < 0 || folder_index >= s_folder_count) return;
  s_folder_current = folder_index;
  strcpy(s_folder_current_title, s_folders[folder_index].title);
  if (!s_folder_window) {
    s_folder_window = window_create();
    if (!s_folder_window) return;
    window_set_window_handlers(s_folder_window, (WindowHandlers){
                                                    .load = folder_window_load,
                                                    .appear = folder_window_appear,
                                                    .unload = folder_window_unload,
                                                });
  }
  window_stack_push(s_folder_window, true);
}

/* ------------------------------------------------------------------ */
/* Search window: QWERTY keyboard + live results                       */
/*                                                                     */
/* Its own window (like PebbleMaps' keyboard window) so the click      */
/* config is ours: BACK taps act as backspace, and with an empty       */
/* query they leave search for the main menu (the system owns BACK     */
/* long-press; apps cannot override it). Keys are touch-driven custom  */
/* layers (no MenuLayer), so touch navigation is switched off while    */
/* the window is shown.                                                */
/* ------------------------------------------------------------------ */

static Window *s_search_window;
static Layer *s_search_layer;
static char s_search_query[SEARCH_QUERY_MAX + 1];
static uint8_t s_search_matches[MAX_RECIPES];
static int s_search_match_count;
static bool s_kb_press_active; /* finger is on a key */
static KbKeyHit s_kb_pressed;
static int s_kb_result_pressed; /* finger is on a result row (-1 = none) */
static AppTimer *s_kb_repeat_timer;

/* Results appear only once the user has typed something. */
static void rebuild_search_matches(void) {
  s_search_match_count = 0;
  if (s_search_query[0] == '\0') return;
  for (int i = 0; i < s_recipe_count && s_search_match_count < MAX_RECIPES;
       i++) {
    if (ci_contains(s_recipe_names[i], s_search_query) ||
        ci_contains(s_recipe_cats[i], s_search_query)) {
      s_search_matches[s_search_match_count++] = (uint8_t)i;
    }
  }
}

static void kb_dirty(void) {
  if (s_search_layer) layer_mark_dirty(s_search_layer);
}

static bool kb_hit_equal(KbKeyHit a, KbKeyHit b) {
  return a.kind == b.kind && a.row == b.row && a.index == b.index;
}

/* --- Layout ---------------------------------------------------------- */
/* Search bar at the top, key panel docked at the bottom, results in
 * between. */
static GRect kb_bar_rect(GRect b) {
  return GRect(6, 6, b.size.w - 12, KB_BAR_H);
}

static GRect kb_panel_rect(GRect b) {
  int top = kbgeom_panel_top(b.size.h);
  return GRect(0, top, b.size.w, b.size.h - top);
}

/* Key geometry (the 20-unit grid, key layout, hit testing) lives in the
 * host-tested kbgeom module; the wrappers below adapt it to GRect. */

/* Key rectangle for drawing; kbgeom works in plain ints. */
static GRect kb_key_rect(GRect b, int row, int index) {
  KbRect kr = kbgeom_key_rect(b.size.w, b.size.h, row, index);
  return GRect(kr.x, kr.y, kr.w, kr.h);
}

/* Nearest key in the touched row (no dead zones). */
static KbKeyHit kb_hit_test(GRect b, GPoint p) {
  return kbgeom_hit_test(b.size.w, b.size.h, p.x, p.y);
}

static int kb_results_top(GRect b) {
  GRect br = kb_bar_rect(b);
  return br.origin.y + br.size.h + 4;
}

static GRect kb_result_rect(GRect b, int i) {
  return GRect(6, kb_results_top(b) + i * KB_RESULT_ROW_H, b.size.w - 12,
               KB_RESULT_ROW_H - 2);
}

static int kb_result_rows_fit(GRect b) {
  int avail = kb_panel_rect(b).origin.y - 4 - kb_results_top(b);
  int n = avail / KB_RESULT_ROW_H;
  return n < 0 ? 0 : n;
}

/* Tappable result rows (the row after them is the "+N more" hint). */
static int kb_results_visible(GRect b) {
  int n = kb_result_rows_fit(b);
  if (n > KB_MAX_RESULT_ROWS) n = KB_MAX_RESULT_ROWS;
  if (s_search_match_count < n) n = s_search_match_count;
  return n;
}

static int kb_result_at(GRect b, GPoint p) {
  int n = kb_results_visible(b);
  for (int i = 0; i < n; i++) {
    GRect r = kb_result_rect(b, i);
    if (grect_contains_point(&r, &p)) return i;
  }
  return -1;
}

/* --- Typing ----------------------------------------------------------- */

static void kb_delete(void) {
  size_t n = strlen(s_search_query);
  if (!n) return;
  s_search_query[n - 1] = '\0';
  rebuild_search_matches();
  kb_dirty();
}

static void kb_append(char ch) {
  size_t n = strlen(s_search_query);
  if (n + 2 > sizeof(s_search_query)) {
    vibes_short_pulse();
    return;
  }
  s_search_query[n] = ch;
  s_search_query[n + 1] = '\0';
  rebuild_search_matches();
  kb_dirty();
}

static void kb_cancel_repeat(void) {
  if (s_kb_repeat_timer) {
    app_timer_cancel(s_kb_repeat_timer);
    s_kb_repeat_timer = NULL;
  }
}

static void kb_repeat_cb(void *data) {
  s_kb_repeat_timer = NULL;
  if (!s_kb_press_active || s_kb_pressed.kind != KbKeyDelete ||
      !s_search_query[0]) {
    return;
  }
  kb_delete();
  s_kb_repeat_timer = app_timer_register(KB_DELETE_REPEAT_MS, kb_repeat_cb,
                                         NULL);
}

static void kb_reset_press(void) {
  kb_cancel_repeat();
  s_kb_press_active = false;
  s_kb_pressed = (KbKeyHit){KbKeyNone, 0, -1, -1};
  s_kb_result_pressed = -1;
}

static void kb_exit_search(void) { window_stack_pop(true); }

static void kb_activate(KbKeyHit hit) {
  switch (hit.kind) {
    case KbKeyChar:
      kb_append(hit.ch);
      break;
    case KbKeySpace: {
      size_t n = strlen(s_search_query);
      if (n && s_search_query[n - 1] != ' ' &&
          n + 2 <= sizeof(s_search_query)) {
        s_search_query[n] = ' ';
        s_search_query[n + 1] = '\0';
        rebuild_search_matches();
        kb_dirty();
      }
      break;
    }
    case KbKeyDelete:
      break; /* delete fires on touchdown and repeats while held */
    case KbKeyDone:
      kb_exit_search();
      break;
    default:
      break;
  }
}

static void kb_pick_result(int i) {
  if (i < 0 || i >= s_search_match_count) return;
  open_detail((int)s_search_matches[i]);
}

/* --- Drawing ---------------------------------------------------------- */

static void kb_draw_key(GContext *ctx, GRect r, const char *label,
                        bool pressed) {
  graphics_context_set_fill_color(ctx, pressed ? th_sel_bg() : th_bg());
  graphics_fill_rect(ctx, r, 4, GCornerNone);
  graphics_context_set_text_color(ctx, pressed ? th_sel_fg() : th_fg());
  bool word = strlen(label) > 1;
  GFont f =
      word ? fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD)
           : fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);
  graphics_draw_text(ctx, label, f,
                     GRect(r.origin.x, r.origin.y + (word ? 3 : 0), r.size.w,
                           r.size.h),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter,
                     NULL);
}

static void kb_key_label(KbKeyHit key, char *buf, size_t len) {
  (void)len;
  switch (key.kind) {
    case KbKeyChar:
      buf[0] = key.ch;
      buf[1] = '\0';
      break;
    case KbKeySpace:
      strcpy(buf, "space");
      break;
    case KbKeyDelete:
      strcpy(buf, "del");
      break;
    case KbKeyDone:
      strcpy(buf, "done");
      break;
    default:
      buf[0] = '\0';
      break;
  }
}

/* Big preview of the key under the finger, drawn above it. */
#define KB_PREVIEW_W 36
#define KB_PREVIEW_H 40
#define KB_PREVIEW_GAP 44

static void kb_draw_preview(GContext *ctx, GRect b, GRect kr, KbKeyHit key) {
  char label[2] = {key.ch, 0};
  int key_cx = kr.origin.x + kr.size.w / 2;
  int head_top = kr.origin.y - KB_PREVIEW_GAP - KB_PREVIEW_H;
  if (head_top < 2) head_top = 2;
  int head_bottom = head_top + KB_PREVIEW_H;
  int head_x = key_cx - KB_PREVIEW_W / 2;
  if (head_x > b.size.w - 2 - KB_PREVIEW_W) head_x = b.size.w - 2 - KB_PREVIEW_W;
  if (head_x < 2) head_x = 2;
  GRect head = GRect(head_x, head_top, KB_PREVIEW_W, KB_PREVIEW_H);
  int tail_cx = key_cx;
  if (tail_cx < head.origin.x + 8) tail_cx = head.origin.x + 8;
  if (tail_cx > head.origin.x + KB_PREVIEW_W - 8) {
    tail_cx = head.origin.x + KB_PREVIEW_W - 8;
  }
  GPoint tp[3] = {{tail_cx - 8, head_bottom - 2},
                  {tail_cx + 8, head_bottom - 2},
                  {tail_cx, head_bottom + 10}};
  GPath tail = {.num_points = 3, .points = tp};

  graphics_context_set_fill_color(ctx, GColorDarkGray);
  graphics_fill_rect(ctx, grect_inset(head, (GEdgeInsets){-2, -2, -2, -2}), 8,
                     GCornerNone);
  graphics_context_set_stroke_color(ctx, GColorDarkGray);
  gpath_draw_outline(ctx, &tail);
  graphics_context_set_fill_color(ctx, GColorWhite);
  graphics_fill_rect(ctx, head, 6, GCornerNone);
  gpath_draw_filled(ctx, &tail);
  graphics_context_set_text_color(ctx, GColorBlack);
  graphics_draw_text(ctx, label, fonts_get_system_font(FONT_KEY_GOTHIC_28_BOLD),
                     GRect(head.origin.x, head.origin.y + 2, head.size.w,
                           head.size.h - 6),
                     GTextOverflowModeFill, GTextAlignmentCenter, NULL);
}

static void kb_format_more(char *buf, size_t len, int n) {
  (void)len;
  int t = 0;
  char digits[4];
  while (n > 0 && t < (int)sizeof(digits)) {
    digits[t++] = (char)('0' + (n % 10));
    n /= 10;
  }
  int i = 0;
  buf[i++] = '+';
  while (t > 0) buf[i++] = digits[--t];
  strcpy(buf + i, " more");
}

static void kb_draw_results(GContext *ctx, GRect b) {
  GFont f = fonts_get_system_font(FONT_KEY_GOTHIC_18);
  if (!touch_service_is_enabled()) {
    graphics_context_set_text_color(ctx, th_dim());
    graphics_draw_text(ctx, "Touch is off - enable it in Settings", f,
                       kb_result_rect(b, 0), GTextOverflowModeTrailingEllipsis,
                       GTextAlignmentCenter, NULL);
    return;
  }
  if (s_search_query[0] == '\0') {
    graphics_context_set_text_color(ctx, th_dim());
    graphics_draw_text(ctx, "Type to search", f, kb_result_rect(b, 0),
                       GTextOverflowModeTrailingEllipsis,
                       GTextAlignmentCenter, NULL);
    return;
  }
  int n = kb_results_visible(b);
  if (n == 0) {
    graphics_context_set_text_color(ctx, th_dim());
    graphics_draw_text(ctx, "No matches", f, kb_result_rect(b, 0),
                       GTextOverflowModeTrailingEllipsis,
                       GTextAlignmentCenter, NULL);
    return;
  }
  for (int i = 0; i < n; i++) {
    GRect r = kb_result_rect(b, i);
    bool hl = s_kb_result_pressed == i;
    if (hl) {
      graphics_context_set_fill_color(ctx, th_sel_bg());
      graphics_fill_rect(ctx, r, 5, GCornerNone);
    }
    graphics_context_set_text_color(ctx, hl ? th_sel_fg() : th_fg());
    graphics_draw_text(ctx, s_recipe_names[s_search_matches[i]], f,
                       GRect(r.origin.x + 6, r.origin.y + 2, r.size.w - 12,
                             r.size.h),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft,
                       NULL);
  }
  /* "+N more" hint when results overflow the visible rows. */
  if (s_search_match_count > n) {
    GRect hr = kb_result_rect(b, n);
    if (hr.origin.y + KB_RESULT_ROW_H <= kb_panel_rect(b).origin.y) {
      char buf[16];
      kb_format_more(buf, sizeof(buf), s_search_match_count - n);
      graphics_context_set_text_color(ctx, th_dim());
      graphics_draw_text(ctx, buf, fonts_get_system_font(FONT_KEY_GOTHIC_14),
                         hr, GTextOverflowModeTrailingEllipsis,
                         GTextAlignmentCenter, NULL);
    }
  }
}

static void kb_draw_bar(GContext *ctx, GRect b) {
  GRect bar = kb_bar_rect(b);
  graphics_context_set_fill_color(ctx, th_bg());
  graphics_fill_rect(ctx, bar, bar.size.h / 2, GCornerNone);
  graphics_context_set_stroke_color(ctx, th_fg());
  graphics_draw_round_rect(ctx, bar, bar.size.h / 2 - 1);

  /* Magnifier: circle + handle, drawn with primitives (no icon assets). */
  int cx = bar.origin.x + 14, cy = bar.origin.y + bar.size.h / 2;
  graphics_context_set_stroke_color(ctx, th_fg());
  graphics_draw_circle(ctx, GPoint(cx, cy - 1), 4);
  graphics_draw_line(ctx, GPoint(cx + 3, cy + 2), GPoint(cx + 6, cy + 5));

  GFont tf = fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);
  GRect tr = GRect(bar.origin.x + 24, bar.origin.y + 4, bar.size.w - 32,
                   KB_BAR_H - 8);
  if (s_search_query[0]) {
    /* Keep the end (where you type) visible. */
    const char *shown = s_search_query;
    while (*shown &&
           graphics_text_layout_get_content_size(
               shown, tf, GRect(0, 0, 1000, 40), GTextOverflowModeFill,
               GTextAlignmentLeft)
               .w > tr.size.w - 4) {
      shown++;
    }
    graphics_context_set_text_color(ctx, th_fg());
    graphics_draw_text(ctx, shown, tf, tr, GTextOverflowModeFill,
                       GTextAlignmentLeft, NULL);
    GSize ts = graphics_text_layout_get_content_size(shown, tf, tr,
                                                     GTextOverflowModeFill,
                                                     GTextAlignmentLeft);
    graphics_context_set_fill_color(ctx, th_fg());
    graphics_fill_rect(
        ctx,
        GRect(tr.origin.x + (int)ts.w + 1, bar.origin.y + 6, 2,
              bar.size.h - 12),
        0, GCornerNone);
  } else {
    graphics_context_set_text_color(ctx, th_dim());
    graphics_draw_text(ctx, "Search recipes...",
                       fonts_get_system_font(FONT_KEY_GOTHIC_18), tr,
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft,
                       NULL);
  }
}

static void kb_update(Layer *layer, GContext *ctx) {
  GRect b = layer_get_bounds(layer);
  graphics_context_set_fill_color(ctx, th_bg());
  graphics_fill_rect(ctx, b, 0, GCornerNone);

  kb_draw_bar(ctx, b);
  kb_draw_results(ctx, b);

  GRect pr = kb_panel_rect(b);
  graphics_context_set_fill_color(ctx, th_panel());
  graphics_fill_rect(ctx, pr, 0, GCornerNone);
  char label[12];
  for (int row = 0; row < KB_ROWS; row++) {
    int count = kbgeom_row_key_count(row);
    for (int i = 0; i < count; i++) {
      KbKeyHit key = kbgeom_key_at(row, i);
      bool pressed = s_kb_press_active && kb_hit_equal(key, s_kb_pressed);
      kb_key_label(key, label, sizeof(label));
      kb_draw_key(ctx, kb_key_rect(b, row, i), label, pressed);
    }
  }
  if (s_kb_press_active && s_kb_pressed.kind == KbKeyChar) {
    kb_draw_preview(ctx, b, kb_key_rect(b, s_kb_pressed.row, s_kb_pressed.index),
                    s_kb_pressed);
  }
}

/* --- Touch ------------------------------------------------------------- */

static void kb_touch_cb(const TouchEvent *e, void *ctx) {
  if (!s_search_layer) return;
  GRect b = layer_get_bounds(s_search_layer);
  GPoint p = GPoint(e->x, e->y);
  bool in_keys = p.y >= kb_panel_rect(b).origin.y - 6;
  KbKeyHit hit = in_keys ? kb_hit_test(b, p) : (KbKeyHit){KbKeyNone, 0, -1, -1};
  switch (e->type) {
    case TouchEvent_Touchdown:
      kb_reset_press();
      if (hit.kind != KbKeyNone) {
        s_kb_press_active = true;
        s_kb_pressed = hit;
        if (hit.kind == KbKeyDelete) {
          /* delete fires right away and repeats while held */
          kb_delete();
          s_kb_repeat_timer = app_timer_register(KB_DELETE_REPEAT_DELAY_MS,
                                                 kb_repeat_cb, NULL);
        }
      } else {
        s_kb_result_pressed = kb_result_at(b, p);
      }
      kb_dirty();
      break;
    case TouchEvent_PositionUpdate:
      if (s_kb_press_active && s_kb_pressed.kind != KbKeyDelete &&
          hit.kind != KbKeyNone && !kb_hit_equal(hit, s_kb_pressed)) {
        /* slide to correct: the highlight follows the finger */
        s_kb_pressed = hit;
        kb_dirty();
      } else if (!s_kb_press_active && s_kb_result_pressed >= 0) {
        int i = kb_result_at(b, p);
        if (i != s_kb_result_pressed) {
          s_kb_result_pressed = i;
          kb_dirty();
        }
      }
      break;
    case TouchEvent_Liftoff: {
      bool was_key = s_kb_press_active;
      KbKeyHit pressed = s_kb_pressed;
      int result = s_kb_result_pressed;
      kb_reset_press();
      if (was_key && pressed.kind != KbKeyDelete) {
        /* released off the keys: use the last key the finger was on */
        kb_activate(hit.kind != KbKeyNone ? hit : pressed);
      } else if (!was_key && result >= 0 && kb_result_at(b, p) == result) {
        kb_pick_result(result);
        return;
      }
      kb_dirty();
      break;
    }
    default:
      break;
  }
}

/* --- Buttons and window ------------------------------------------------- */

static void kb_back_cb(ClickRecognizerRef rec, void *ctx) {
  /* BACK = backspace while typing. With an empty query it leaves search
   * and returns to the main menu. (The system owns BACK long-press -
   * apps cannot override it - so leaving via BACK uses the empty-query
   * path instead.) */
  if (s_search_query[0]) {
    kb_delete();
  } else {
    kb_exit_search();
  }
}
static void kb_select_cb(ClickRecognizerRef rec, void *ctx) { kb_exit_search(); }
static void kb_up_cb(ClickRecognizerRef rec, void *ctx) { kb_delete(); }
static void kb_down_cb(ClickRecognizerRef rec, void *ctx) {
  kb_activate((KbKeyHit){KbKeySpace, 0, 3, 1});
}

static void kb_click_config(void *context) {
  /* BACK taps act as backspace; with an empty query they leave search. */
  window_single_click_subscribe(BUTTON_ID_BACK, kb_back_cb);
  window_single_click_subscribe(BUTTON_ID_SELECT, kb_select_cb);
  window_single_repeating_click_subscribe(BUTTON_ID_UP, 150, kb_up_cb);
  window_single_click_subscribe(BUTTON_ID_DOWN, kb_down_cb);
}

static void kb_window_load(Window *w) {
  Layer *root = window_get_root_layer(w);
  s_search_layer = layer_create(layer_get_bounds(root));
  if (s_search_layer) {
    layer_set_update_proc(s_search_layer, kb_update);
    layer_add_child(root, s_search_layer);
  }
}

static void kb_window_appear(Window *w) {
  /* Swipes type on the keys; they don't navigate. */
  app_touch_navigation_enable(false);
  touch_service_subscribe(kb_touch_cb, NULL);
}

static void kb_window_disappear(Window *w) {
  kb_reset_press();
  touch_service_unsubscribe();
  app_touch_navigation_enable(true);
}

static void kb_window_unload(Window *w) {
  kb_cancel_repeat();
  if (s_search_layer) {
    layer_destroy(s_search_layer);
    s_search_layer = NULL;
  }
}

static void open_search(void) {
  s_search_query[0] = '\0';
  rebuild_search_matches();
  kb_reset_press();
  if (!s_search_window) {
    s_search_window = window_create();
    if (!s_search_window) return;
    window_set_click_config_provider(s_search_window, kb_click_config);
    window_set_window_handlers(s_search_window, (WindowHandlers){
                                                    .load = kb_window_load,
                                                    .appear = kb_window_appear,
                                                    .disappear =
                                                        kb_window_disappear,
                                                    .unload = kb_window_unload,
                                                });
  }
  window_stack_push(s_search_window, true);
}

/* ------------------------------------------------------------------ */
/* Settings window: theme toggle                                       */
/* ------------------------------------------------------------------ */

static Window *s_settings_window;
static Layer *s_settings_layer;

#define SETTINGS_ROW_H 28

/* The four option rows, top to bottom: Light, Dark, Small, Large. */
static GRect settings_option_rect(GRect b, int i) {
  static const int tops[4] = {24, 56, 112, 144};
  return GRect(8, tops[i], b.size.w - 16, SETTINGS_ROW_H);
}

/* Button focus: 0=Light 1=Dark 2=Small 3=Large */
static int s_settings_cursor;

static void settings_layer_update(Layer *layer, GContext *ctx) {
  GRect b = layer_get_bounds(layer);
  graphics_context_set_fill_color(ctx, th_bg());
  graphics_fill_rect(ctx, b, 0, GCornerNone);

  GFont lbl_font = fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);
  graphics_context_set_text_color(ctx, th_dim());
  graphics_draw_text(ctx, "Theme", lbl_font, GRect(8, 4, b.size.w - 16, 18),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft,
                     NULL);
  graphics_draw_text(ctx, "Text size", lbl_font,
                     GRect(8, 92, b.size.w - 16, 18),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft,
                     NULL);

  static const char *labels[4] = {"Light", "Dark", "Small", "Large"};
  GFont opt_font = fonts_get_system_font(FONT_KEY_GOTHIC_18);
  for (int i = 0; i < 4; i++) {
    bool active = (i == 0 && !s_theme_dark) || (i == 1 && s_theme_dark) ||
                  (i == 2 && !s_text_large) || (i == 3 && s_text_large);
    GRect r = settings_option_rect(b, i);
    graphics_context_set_fill_color(ctx, active ? th_sel_bg() : th_panel());
    graphics_fill_rect(ctx, r, 6, GCornerNone);
    graphics_context_set_text_color(ctx, active ? th_sel_fg() : th_fg());
    graphics_draw_text(ctx, labels[i], opt_font,
                       GRect(r.origin.x + 10, r.origin.y + 4, r.size.w - 20,
                             20),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft,
                       NULL);
    if (i == s_settings_cursor) {
      /* ring around the button-focused row */
      graphics_context_set_stroke_color(ctx, active ? th_sel_fg() : th_fg());
      graphics_draw_rect(ctx, grect_inset(r, (GEdgeInsets){2, 2, 2, 2}));
    }
  }

  graphics_context_set_text_color(ctx, th_dim());
  graphics_draw_text(ctx, "Tap or UP/DOWN + SELECT",
                     fonts_get_system_font(FONT_KEY_GOTHIC_14),
                     GRect(8, b.size.h - 22, b.size.w - 16, 16),
                     GTextOverflowModeTrailingEllipsis,
                     GTextAlignmentCenter, NULL);
}

static void settings_apply_option(int i) {
  bool changed = false;
  if (i == 0) changed = theme_set(false);          /* Light */
  else if (i == 1) changed = theme_set(true);      /* Dark */
  else if (i == 2) changed = text_size_set(false); /* Small */
  else if (i == 3) changed = text_size_set(true);  /* Large */
  if (changed) vibes_short_pulse();
  if (s_settings_layer) layer_mark_dirty(s_settings_layer);
}

static void settings_touch_cb(const TouchEvent *e, void *ctx) {
  if (!s_settings_layer || e->type != TouchEvent_Touchdown) return;
  GRect b = layer_get_bounds(s_settings_layer);
  GPoint p = GPoint(e->x, e->y);
  for (int i = 0; i < 4; i++) {
    GRect r = settings_option_rect(b, i);
    if (grect_contains_point(&r, &p)) {
      s_settings_cursor = i;
      settings_apply_option(i);
      return;
    }
  }
}

static void settings_up_cb(ClickRecognizerRef rec, void *ctx) {
  if (s_settings_cursor > 0) s_settings_cursor--;
  if (s_settings_layer) layer_mark_dirty(s_settings_layer);
}

static void settings_down_cb(ClickRecognizerRef rec, void *ctx) {
  if (s_settings_cursor < 3) s_settings_cursor++;
  if (s_settings_layer) layer_mark_dirty(s_settings_layer);
}

static void settings_select_cb(ClickRecognizerRef rec, void *ctx) {
  settings_apply_option(s_settings_cursor);
}

static void settings_click_config(void *context) {
  /* UP/DOWN move the focus; SELECT applies the focused option. BACK pops
   * (system default). */
  window_single_click_subscribe(BUTTON_ID_UP, settings_up_cb);
  window_single_click_subscribe(BUTTON_ID_DOWN, settings_down_cb);
  window_single_click_subscribe(BUTTON_ID_SELECT, settings_select_cb);
}

static void settings_window_load(Window *w) {
  Layer *root = window_get_root_layer(w);
  s_settings_layer = layer_create(layer_get_bounds(root));
  if (s_settings_layer) {
    layer_set_update_proc(s_settings_layer, settings_layer_update);
    layer_add_child(root, s_settings_layer);
  }
}

static void settings_window_appear(Window *w) {
  s_settings_cursor = s_theme_dark ? 1 : 0; /* start on the active theme */
  touch_service_subscribe(settings_touch_cb, NULL);
  if (s_settings_layer) layer_mark_dirty(s_settings_layer);
}

static void settings_window_disappear(Window *w) {
  touch_service_unsubscribe();
}

static void settings_window_unload(Window *w) {
  if (s_settings_layer) {
    layer_destroy(s_settings_layer);
    s_settings_layer = NULL;
  }
}

static void open_settings(void) {
  if (!s_settings_window) {
    s_settings_window = window_create();
    if (!s_settings_window) return;
    window_set_click_config_provider(s_settings_window, settings_click_config);
    window_set_window_handlers(s_settings_window, (WindowHandlers){
                                                      .load = settings_window_load,
                                                      .appear = settings_window_appear,
                                                      .disappear =
                                                          settings_window_disappear,
                                                      .unload = settings_window_unload,
                                                  });
  }
  window_stack_push(s_settings_window, true);
}

/* ------------------------------------------------------------------ */
/* List window (top level + search mode)                               */
/* ------------------------------------------------------------------ */

/* Top-level row kinds. */
#define TOP_SEARCH 0u
#define TOP_EMPTY 1u
#define TOP_FOLDER 2u
#define TOP_SYNC 3u
#define TOP_SETTINGS 4u

static uint16_t top_level_rows(void) {
  uint16_t rows = 1; /* Search */
  if (s_recipe_count == 0) rows += 1;
  rows += (uint16_t)s_folder_count;
  rows += 1; /* Sync */
  rows += 1; /* Settings */
  return rows;
}

/* Resolve a top-level row; for TOP_FOLDER, *folder gets the index. */
static uint8_t top_item_at(uint16_t row, uint8_t *folder) {
  *folder = 0;
  if (row == 0) return TOP_SEARCH;
  uint16_t total = top_level_rows();
  if (row == total - 1) return TOP_SETTINGS;
  if (row == total - 2) return TOP_SYNC;
  uint16_t r = row;
  if (s_recipe_count == 0) {
    if (r == 1) return TOP_EMPTY;
    r -= 1;
  }
  if (r >= 1 && r <= (uint16_t)s_folder_count) {
    *folder = (uint8_t)(r - 1);
    return TOP_FOLDER;
  }
  return TOP_SYNC;
}

static uint16_t menu_get_num_rows(MenuLayer *menu, uint16_t section_index,
                                  void *data) {
  (void)menu;
  (void)section_index;
  (void)data;
  return top_level_rows();
}

static void menu_draw_row(GContext *ctx, const Layer *cell_layer,
                          MenuIndex *cell_index, void *data) {
  uint16_t row = cell_index->row;
  uint8_t folder = 0;
  switch (top_item_at(row, &folder)) {
    case TOP_SEARCH:
      draw_menu_row(ctx, cell_layer, "Search", "Find a recipe by name");
      break;
    case TOP_EMPTY:
      draw_menu_row(ctx, cell_layer, "No recipes yet", "Sync from your phone");
      break;
    case TOP_FOLDER:
      draw_menu_row(ctx, cell_layer, s_folders[folder].title,
                    folder_subtitle(&s_folders[folder]));
      break;
    case TOP_SETTINGS:
      draw_menu_row(ctx, cell_layer, "Settings",
                    s_theme_dark ? "Theme: Dark" : "Theme: Light");
      break;
    default:
      draw_menu_row(ctx, cell_layer, "Sync from phone", NULL);
      break;
  }
}

static void menu_select_click(MenuLayer *menu, MenuIndex *cell_index,
                              void *data) {
  uint8_t folder = 0;
  switch (top_item_at(cell_index->row, &folder)) {
    case TOP_SEARCH:
      open_search();
      break;
    case TOP_EMPTY:
      start_sync("Loading recipes...", false);
      break;
    case TOP_FOLDER:
      open_folder(folder);
      break;
    case TOP_SETTINGS:
      open_settings();
      break;
    default:
      start_sync("Syncing recipes...", false);
      break;
  }
}

static void list_window_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(root);

  /* Themed background behind the menu (shows through gaps/overscroll). */
  s_list_bg = layer_create(bounds);
  if (s_list_bg) {
    layer_set_update_proc(s_list_bg, themed_background_update_proc);
    layer_add_child(root, s_list_bg);
  }

  s_menu = menu_layer_create(bounds);
  if (s_menu) {
    MenuLayerCallbacks callbacks = {
        .get_num_rows = menu_get_num_rows,
        .draw_row = menu_draw_row,
        .select_click = menu_select_click,
    };
    menu_layer_set_callbacks(s_menu, NULL, callbacks);
    menu_layer_set_click_config_onto_window(s_menu, window);
    layer_add_child(root, menu_layer_get_layer(s_menu));
  }

  /* Status toast, centered, hidden until needed. */
  s_overlay = text_layer_create(
      GRect(8, bounds.size.h / 2 - 22, bounds.size.w - 16, 44));
  if (s_overlay) {
    text_layer_set_background_color(s_overlay, GColorBlack);
    text_layer_set_text_color(s_overlay, GColorWhite);
    text_layer_set_text_alignment(s_overlay, GTextAlignmentCenter);
    text_layer_set_font(s_overlay, fonts_get_system_font(FONT_KEY_GOTHIC_18));
    layer_set_hidden(text_layer_get_layer(s_overlay), true);
    layer_add_child(root, text_layer_get_layer(s_overlay));
  }
}

static void list_window_appear(Window *window) {
  if (s_list_bg) layer_mark_dirty(s_list_bg);
  if (s_overlay) {
    text_layer_set_background_color(s_overlay, th_sel_bg());
    text_layer_set_text_color(s_overlay, th_sel_fg());
  }
  if (s_menu) menu_layer_reload_data(s_menu);
}

static void list_window_unload(Window *window) {
  if (s_list_bg) {
    layer_destroy(s_list_bg);
    s_list_bg = NULL;
  }
  if (s_overlay) {
    text_layer_destroy(s_overlay);
    s_overlay = NULL;
  }
  if (s_menu) {
    menu_layer_destroy(s_menu);
    s_menu = NULL;
  }
}

/* ------------------------------------------------------------------ */
/* App lifecycle                                                       */
/* ------------------------------------------------------------------ */

static void prv_init(void) {
  /* Let the system bridge touches to menu/scroll navigation (emery). */
  app_touch_navigation_enable(true);

  settings_migrate_keys();
  theme_load();
  text_size_load();

  if (storage_load()) {
    rebuild_menu_index();
    APP_LOG(APP_LOG_LEVEL_INFO, "loaded %d stored recipes", s_recipe_count);
  }

  /* Register callbacks before opening, so nothing is NACK'd early.
   * (SDK 4.44: callbacks take no context argument; context comes from
   * app_message_set_context().) */
  app_message_register_inbox_received(inbox_received);
  app_message_register_inbox_dropped(inbox_dropped_cb);
  app_message_register_outbox_failed(outbox_failed_cb);
  AppMessageResult am = app_message_open(app_message_inbox_size_maximum(),
                                         app_message_outbox_size_maximum());
  if (am != APP_MSG_OK) {
    APP_LOG(APP_LOG_LEVEL_WARNING, "app_message_open failed: %d", (int)am);
  }

  s_list_window = window_create();
  if (s_list_window) {
    window_set_window_handlers(s_list_window, (WindowHandlers){
                                                  .load = list_window_load,
                                                  .appear = list_window_appear,
                                                  .unload = list_window_unload,
                                              });
    window_stack_push(s_list_window, true);
  }

  /* First run (or wiped storage): try to pull the starter library from
   * the phone right away. A single outbound message - the phone paces
   * its chunk replies. Retries cover a slow JS start-up. */
  if (s_recipe_count == 0) {
    start_sync("Loading recipes...", true);
  } else if (strncmp(s_pack, "JIGGER1", 7) == 0) {
    /* Stored pack predates categories/favorites (v1.0/v1.1); refresh it
     * from the phone once so the upgrade is seamless. The phone's pack
     * is the source of truth, and favorite changes are forwarded to it,
     * so nothing is lost. If the phone is unreachable the old pack
     * keeps working. */
    start_sync("Updating recipes...", true);
  }
}

static void prv_deinit(void) {
  if (s_sync_timer) {
    app_timer_cancel(s_sync_timer);
    s_sync_timer = NULL;
  }
  if (s_overlay_timer) {
    app_timer_cancel(s_overlay_timer);
    s_overlay_timer = NULL;
  }
  if (s_detail_feedback_timer) {
    app_timer_cancel(s_detail_feedback_timer);
    s_detail_feedback_timer = NULL;
  }
  if (s_detail_tap_timer) {
    app_timer_cancel(s_detail_tap_timer);
    s_detail_tap_timer = NULL;
  }
  cancel_retry_timer();
  /* window_stack_pop() does not destroy windows; the app owns them. */
  if (s_search_window) {
    window_destroy(s_search_window); /* fires unload -> layer freed */
    s_search_window = NULL;
  }
  if (s_detail_window) {
    window_destroy(s_detail_window); /* fires unload -> layers freed */
    s_detail_window = NULL;
  }
  if (s_folder_window) {
    window_destroy(s_folder_window); /* fires unload -> layers freed */
    s_folder_window = NULL;
  }
  if (s_settings_window) {
    window_destroy(s_settings_window); /* fires unload -> layers freed */
    s_settings_window = NULL;
  }
  if (s_list_window) {
    window_destroy(s_list_window); /* fires unload -> layers freed */
    s_list_window = NULL;
  }
}

int main(void) {
  prv_init();
  APP_LOG(APP_LOG_LEVEL_INFO, "Jigger up: %d recipes stored", s_recipe_count);
  app_event_loop();
  prv_deinit();
}