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
 *   - Search: a pinned search bar shows the typed query; an on-screen
 *     letter keyboard (A-Z, Space, Delete, Done) feeds a case-insensitive
 *     substring filter over names and categories. Results appear only
 *     once the user has typed something.
 *   - Favorites: long-press a recipe (folder or search results) or
 *     long-press SELECT (detail) to toggle; persisted and forwarded to
 *     the phone so its copy of the pack stays in sync.
 *   - ScrollLayer detail view with ingredients and numbered steps.
 * Touch navigation is enabled so the touchscreen drives everything.
 */

#include <pebble.h>

#include "pack.h"

/* ------------------------------------------------------------------ */
/* Limits                                                              */
/* ------------------------------------------------------------------ */

#define PACK_MAX_BYTES 8192 /* must match src/pkjs/pack.js MAX_PACK_BYTES */
#define MAX_RECIPES 64      /* must match src/pkjs/pack.js MAX_RECIPES */
#define DETAIL_TEXT_MAX 4096

#define SYNC_TIMEOUT_MS 15000
#define OVERLAY_HIDE_MS 3500
/* The phone's JS environment can need a moment after a fresh launch;
 * retry the launch-time auto-sync a couple of times before giving up. */
#define AUTO_SYNC_MAX_RETRIES 2
#define AUTO_SYNC_RETRY_MS 2500

#define SEARCH_QUERY_MAX 24
#define MENU_HEADER_HEIGHT 26
/* Pinned search bar (overlay) and the spacer header that keeps the
 * first result row from hiding underneath it. */
#define SEARCH_BAR_HEIGHT 30

/* Search keyboard rows: A-Z, then Space, Delete, Done. */
#define SEARCH_KEYS_COUNT 29
#define SEARCH_KEY_SPACE 26
#define SEARCH_KEY_DELETE 27
#define SEARCH_KEY_DONE 28

/* Persistent storage layout (key/value Storage API). */
#define KEY_FORMAT_VERSION 0u
#define KEY_CHUNK_COUNT 1u
#define KEY_CHUNK_BASE 2u
#define STORAGE_FORMAT_VERSION 1
#define STORE_CHUNK_SIZE 240u /* < PERSIST_DATA_MAX_LENGTH (256) */
#define STORE_MAX_CHUNKS ((PACK_MAX_BYTES + STORE_CHUNK_SIZE - 1) / STORE_CHUNK_SIZE)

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
static TextLayer *s_folder_overlay;
static char s_folder_current_title[PACK_CATEGORY_MAX + 1];
static int s_folder_current;

/* Rebuild scratch (static: keep the app-message stack small). */
static uint8_t s_idx_scratch[MAX_RECIPES];
static char s_cat_scratch[MAX_RECIPES][PACK_CATEGORY_MAX + 1];
static int s_cat_scratch_count;

/* Search mode. */
static bool s_search_mode;
static char s_search_query[SEARCH_QUERY_MAX + 1];
static uint8_t s_search_matches[MAX_RECIPES];
static int s_search_match_count;

/* Parser scratch and detail-view buffers (static: keep stack use small). */
static char s_line[PACK_LINE_MAX];
static char s_cat_line[PACK_CATEGORY_MAX + 1];
static char s_detail_name[PACK_NAME_MAX + 1];
static char s_detail_text[DETAIL_TEXT_MAX + 1];
static int s_detail_ordinal;

/* List window. */
static Window *s_list_window;
static MenuLayer *s_menu;
static TextLayer *s_overlay;
static TextLayer *s_search_bar; /* pinned search bar (search mode only) */

/* Status overlay bookkeeping (list and folder windows share one timer). */
static TextLayer *s_overlay_target;

/* Detail window (created once, reused). */
static Window *s_detail_window;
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
  graphics_context_set_fill_color(ctx, GColorBlack);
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
  text_layer_set_text(s_detail_header, s_detail_name); /* static buffer */

  GRect bounds = layer_get_bounds(window_get_root_layer(s_detail_window));
  const int text_w = bounds.size.w - 16;
  GFont body_font = fonts_get_system_font(FONT_KEY_GOTHIC_18);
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

  /* Opaque dark background first: the app theme is light-on-black and
   * layer defaults vary by platform. */
  Layer *background = layer_create(bounds);
  if (background) {
    layer_set_update_proc(background, detail_background_update_proc);
    layer_add_child(root, background);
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

static void detail_window_appear(Window *window) {
  /* Refresh for the recipe selected before this push; reset scrolling. */
  detail_apply_content();
}

static void detail_window_unload(Window *window) {
  /* The window is being deinited (app exit): free the layers. */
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
  graphics_context_set_fill_color(ctx, GColorLightGray);
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);
  graphics_context_set_text_color(ctx, GColorBlack);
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
  menu_cell_basic_draw(ctx, cell_layer, s_recipe_names[ordinal], NULL, NULL);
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
  if (s_folder_menu) menu_layer_reload_data(s_folder_menu);
}

static void folder_window_unload(Window *window) {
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
/* Search mode                                                         */
/* ------------------------------------------------------------------ */

static const char *const k_search_keys[SEARCH_KEYS_COUNT] = {
    "A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M",
    "N", "O", "P", "Q", "R", "S", "T", "U", "V", "W", "X", "Y", "Z",
    "Space", "Delete", "Done",
};

/* The pinned search bar shows the query (or a placeholder) and stays
 * visible wherever the keyboard is scrolled. */
static void update_search_bar(void) {
  if (!s_search_bar) return;
  if (s_search_query[0] != '\0') {
    text_layer_set_text_color(s_search_bar, GColorBlack);
    text_layer_set_text(s_search_bar, s_search_query); /* static buffer */
  } else {
    text_layer_set_text_color(s_search_bar, GColorDarkGray);
    text_layer_set_text(s_search_bar, "Search recipes...");
  }
}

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

static void exit_search_mode(void) {
  s_search_mode = false;
  s_search_query[0] = '\0';
  if (s_search_bar) {
    layer_set_hidden(text_layer_get_layer(s_search_bar), true);
  }
  if (s_menu) menu_layer_reload_data(s_menu);
}

static void enter_search_mode(void) {
  s_search_mode = true;
  s_search_query[0] = '\0';
  update_search_bar();
  if (s_search_bar) {
    layer_set_hidden(text_layer_get_layer(s_search_bar), false);
  }
  rebuild_search_matches();
  if (s_menu) {
    menu_layer_reload_data(s_menu);
    menu_layer_set_selected_index(s_menu,
                                  (MenuIndex){.section = 0, .row = 0},
                                  MenuRowAlignTop, false);
  }
}

static void handle_search_key(uint16_t row) {
  if (row == SEARCH_KEY_DONE) {
    exit_search_mode();
    return;
  }
  size_t qlen = strlen(s_search_query);
  if (row == SEARCH_KEY_DELETE) {
    if (qlen > 0) s_search_query[qlen - 1] = '\0';
  } else if (row == SEARCH_KEY_SPACE) {
    if (qlen < SEARCH_QUERY_MAX) {
      s_search_query[qlen] = ' ';
      s_search_query[qlen + 1] = '\0';
    }
  } else if (row < 26) {
    if (qlen < SEARCH_QUERY_MAX) {
      s_search_query[qlen] = (char)('A' + row);
      s_search_query[qlen + 1] = '\0';
    }
  } else {
    return;
  }
  update_search_bar();
  rebuild_search_matches();
  if (s_menu) {
    menu_layer_reload_data(s_menu);
    /* Keep the selection on the key that was just pressed. */
    menu_layer_set_selected_index(s_menu,
                                  (MenuIndex){.section = 1, .row = row},
                                  MenuRowAlignCenter, false);
  }
}

/* ------------------------------------------------------------------ */
/* List window (top level + search mode)                               */
/* ------------------------------------------------------------------ */

/* Top-level row kinds. */
#define TOP_SEARCH 0u
#define TOP_EMPTY 1u
#define TOP_FOLDER 2u
#define TOP_SYNC 3u

static uint16_t top_level_rows(void) {
  uint16_t rows = 1; /* Search */
  if (s_recipe_count == 0) rows += 1;
  rows += (uint16_t)s_folder_count;
  rows += 1; /* Sync */
  return rows;
}

/* Resolve a top-level row; for TOP_FOLDER, *folder gets the index. */
static uint8_t top_item_at(uint16_t row, uint8_t *folder) {
  *folder = 0;
  if (row == 0) return TOP_SEARCH;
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

static uint16_t menu_get_num_sections(MenuLayer *menu, void *data) {
  (void)menu;
  (void)data;
  return s_search_mode ? 2 : 1;
}

static uint16_t menu_get_num_rows(MenuLayer *menu, uint16_t section_index,
                                  void *data) {
  (void)menu;
  (void)data;
  if (s_search_mode) {
    if (section_index == 0) {
      /* Results only after typing; one hint row otherwise. */
      return s_search_match_count > 0 ? (uint16_t)s_search_match_count : 1;
    }
    return SEARCH_KEYS_COUNT;
  }
  return top_level_rows();
}

static int16_t menu_get_header_height(MenuLayer *menu, uint16_t section_index,
                                      void *data) {
  (void)menu;
  (void)data;
  /* Search: spacer under the pinned bar so the first result row never
   * hides underneath it. Keyboard section: no header. Top level: none. */
  if (s_search_mode && section_index == 0) return SEARCH_BAR_HEIGHT;
  return 0;
}

static void menu_draw_header(GContext *ctx, const Layer *cell_layer,
                             uint16_t section_index, void *data) {
  /* The search bar is a pinned overlay; headers only reserve space. */
  (void)ctx;
  (void)cell_layer;
  (void)section_index;
  (void)data;
}

static void menu_draw_row(GContext *ctx, const Layer *cell_layer,
                          MenuIndex *cell_index, void *data) {
  uint16_t section = cell_index->section;
  uint16_t row = cell_index->row;

  if (s_search_mode) {
    if (section == 0) {
      if (s_search_match_count == 0) {
        menu_cell_basic_draw(ctx, cell_layer,
                             s_search_query[0] ? "No matches"
                                               : "Type to search",
                             NULL, NULL);
      } else {
        menu_cell_basic_draw(ctx, cell_layer,
                             s_recipe_names[s_search_matches[row]], NULL, NULL);
      }
      return;
    }
    if (section == 1 && row < SEARCH_KEYS_COUNT) {
      menu_cell_basic_draw(ctx, cell_layer, k_search_keys[row], NULL, NULL);
    }
    return;
  }

  uint8_t folder = 0;
  switch (top_item_at(row, &folder)) {
    case TOP_SEARCH:
      menu_cell_basic_draw(ctx, cell_layer, "Search",
                           "Find a recipe by name", NULL);
      break;
    case TOP_EMPTY:
      menu_cell_basic_draw(ctx, cell_layer, "No recipes yet",
                           "Sync from your phone", NULL);
      break;
    case TOP_FOLDER:
      menu_cell_basic_draw(ctx, cell_layer, s_folders[folder].title,
                           folder_subtitle(&s_folders[folder]), NULL);
      break;
    default:
      menu_cell_basic_draw(ctx, cell_layer, "Sync from phone", NULL, NULL);
      break;
  }
}

static void menu_select_click(MenuLayer *menu, MenuIndex *cell_index,
                              void *data) {
  uint16_t section = cell_index->section;
  uint16_t row = cell_index->row;

  if (s_search_mode) {
    if (section == 0) {
      if (s_search_match_count > 0 && row < (uint16_t)s_search_match_count) {
        open_detail((int)s_search_matches[row]);
      }
    } else if (section == 1 && row < SEARCH_KEYS_COUNT) {
      handle_search_key(row);
    }
    return;
  }

  uint8_t folder = 0;
  switch (top_item_at(row, &folder)) {
    case TOP_SEARCH:
      enter_search_mode();
      break;
    case TOP_EMPTY:
      start_sync("Loading recipes...", false);
      break;
    case TOP_FOLDER:
      open_folder(folder);
      break;
    default:
      start_sync("Syncing recipes...", false);
      break;
  }
}

static void menu_select_long_click(MenuLayer *menu, MenuIndex *cell_index,
                                   void *data) {
  /* Top level rows are folders/actions; recipes are favorited from
   * inside a folder, search results, or the detail view. */
  (void)menu;
  (void)cell_index;
  (void)data;
}

static void list_window_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(root);

  s_menu = menu_layer_create(bounds);
  if (s_menu) {
    MenuLayerCallbacks callbacks = {
        .get_num_sections = menu_get_num_sections,
        .get_num_rows = menu_get_num_rows,
        .get_header_height = menu_get_header_height,
        .draw_header = menu_draw_header,
        .draw_row = menu_draw_row,
        .select_click = menu_select_click,
        .select_long_click = menu_select_long_click,
    };
    menu_layer_set_callbacks(s_menu, NULL, callbacks);
    menu_layer_set_click_config_onto_window(s_menu, window);
    layer_add_child(root, menu_layer_get_layer(s_menu));
  }

  /* Pinned search bar (search mode only): field-like white strip with
   * the typed query, always visible above the scrolling menu. */
  s_search_bar = text_layer_create(
      GRect(6, 2, bounds.size.w - 12, SEARCH_BAR_HEIGHT - 4));
  if (s_search_bar) {
    text_layer_set_background_color(s_search_bar, GColorWhite);
    text_layer_set_text_color(s_search_bar, GColorDarkGray);
    text_layer_set_font(s_search_bar,
                        fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD));
    text_layer_set_text(s_search_bar, "Search recipes...");
    layer_set_hidden(text_layer_get_layer(s_search_bar), true);
    layer_add_child(root, text_layer_get_layer(s_search_bar));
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

static void list_window_unload(Window *window) {
  if (s_search_bar) {
    text_layer_destroy(s_search_bar);
    s_search_bar = NULL;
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
  cancel_retry_timer();
  /* window_stack_pop() does not destroy windows; the app owns them. */
  if (s_detail_window) {
    window_destroy(s_detail_window); /* fires unload -> layers freed */
    s_detail_window = NULL;
  }
  if (s_folder_window) {
    window_destroy(s_folder_window); /* fires unload -> layers freed */
    s_folder_window = NULL;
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