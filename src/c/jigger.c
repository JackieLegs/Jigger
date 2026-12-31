/*
 * Jigger — cocktail recipes on your wrist (Pebble Time 2 / emery).
 *
 * Watch side. Recipes live in a JIGGER1 pack (see src/c/pack.h):
 *   - loaded from persistent storage at launch,
 *   - refreshed from the phone over AppMessage (chunked text),
 *   - stored locally so the app works standalone after the first sync.
 *
 * Phone side (src/pkjs/) owns importing: a bundled starter library plus
 * packs saved from the hosted config page (config/index.html).
 *
 * UI: a MenuLayer list of recipes (+ a "Sync from phone" row) and a
 * ScrollLayer detail view with ingredients and numbered instructions.
 * Touch navigation is enabled so the touchscreen drives both.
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

/* Parsed recipe-name index for the menu. */
static char s_names[MAX_RECIPES][PACK_NAME_MAX + 1];
static int s_name_count;

/* Parser scratch and detail-view buffers (static: keep stack use small). */
static char s_line[PACK_LINE_MAX];
static char s_detail_name[PACK_NAME_MAX + 1];
static char s_detail_text[DETAIL_TEXT_MAX + 1];

/* List window. */
static Window *s_list_window;
static MenuLayer *s_menu;
static TextLayer *s_overlay;

/* Detail window (created per visit). */
static Window *s_detail_window;
static ScrollLayer *s_scroll;
static TextLayer *s_detail_header;
static TextLayer *s_detail_body;

/* Timers. */
static AppTimer *s_sync_timer;
static AppTimer *s_overlay_timer;
static AppTimer *s_retry_timer;

/* Sync session flags. */
static bool s_auto_sync;        /* current sync is the launch-time auto-sync */
static int s_auto_sync_retries; /* auto-sync retries used so far */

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
/* Name index                                                          */
/* ------------------------------------------------------------------ */

typedef struct {
  int count;
} NameIndexCtx;

static void name_index_cb(const char *name, void *ctx) {
  NameIndexCtx *c = (NameIndexCtx *)ctx;
  if (c->count >= MAX_RECIPES) return;
  strncpy(s_names[c->count], name, PACK_NAME_MAX);
  s_names[c->count][PACK_NAME_MAX] = '\0';
  c->count++;
}

static void rebuild_name_index(void) {
  NameIndexCtx ctx = {.count = 0};
  PackHandlers handlers = {
      .recipe = name_index_cb,
      .ingredient = NULL,
      .step = NULL,
  };
  pack_parse(s_pack, s_line, sizeof(s_line), &handlers, &ctx);
  s_name_count = ctx.count;
}

/* ------------------------------------------------------------------ */
/* Overlay (sync status toast)                                         */
/* ------------------------------------------------------------------ */

static void set_overlay(const char *text) {
  if (!s_overlay) return;
  if (!text) {
    layer_set_hidden(text_layer_get_layer(s_overlay), true);
    return;
  }
  text_layer_set_text(s_overlay, text); /* static literals only */
  layer_set_hidden(text_layer_get_layer(s_overlay), false);
}

static void overlay_hide_cb(void *context) {
  s_overlay_timer = NULL;
  set_overlay(NULL);
}

static void show_overlay_temporary(const char *text) {
  set_overlay(text);
  if (s_overlay_timer) app_timer_cancel(s_overlay_timer);
  s_overlay_timer = app_timer_register(OVERLAY_HIDE_MS, overlay_hide_cb, NULL);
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
  rebuild_name_index();

  s_syncing = false;
  reset_rx();
  set_overlay(NULL);
  if (s_menu) menu_layer_reload_data(s_menu);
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
  int target; /* 0-based recipe index to collect */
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

static void detail_recipe_cb(const char *name, void *ctx) {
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

static bool build_detail(int recipe_index) {
  DetailCtx d = {
      .target = recipe_index,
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
  if (!pack_parse(s_pack, s_line, sizeof(s_line), &handlers, &d)) {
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

static void detail_click_config(void *context) {
  window_single_click_subscribe(BUTTON_ID_BACK, detail_back_cb);
  window_single_click_subscribe(BUTTON_ID_SELECT, detail_back_cb);
  window_single_click_subscribe(BUTTON_ID_UP, detail_up_cb);
  window_single_click_subscribe(BUTTON_ID_DOWN, detail_down_cb);
}

static void open_detail(int recipe_index) {
  if (!build_detail(recipe_index)) {
    APP_LOG(APP_LOG_LEVEL_WARNING, "recipe %d not found", recipe_index);
    return;
  }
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
/* List window (MenuLayer)                                             */
/* ------------------------------------------------------------------ */

static uint16_t menu_get_num_rows(MenuLayer *menu, uint16_t section_index,
                                  void *data) {
  (void)menu;
  (void)section_index;
  uint16_t rows = (uint16_t)(s_name_count > 0 ? s_name_count : 1);
  return rows + 1; /* plus the sync row */
}

static void menu_draw_row(GContext *ctx, const Layer *cell_layer,
                          MenuIndex *cell_index, void *data) {
  uint16_t row = cell_index->row;
  if (s_name_count == 0) {
    if (row == 0) {
      menu_cell_basic_draw(ctx, cell_layer, "No recipes yet",
                           "Sync from your phone", NULL);
    } else {
      menu_cell_basic_draw(ctx, cell_layer, "Sync from phone", NULL, NULL);
    }
    return;
  }
  if (row < (uint16_t)s_name_count) {
    menu_cell_basic_draw(ctx, cell_layer, s_names[row], NULL, NULL);
  } else {
    menu_cell_basic_draw(ctx, cell_layer, "Sync from phone", NULL, NULL);
  }
}

static void menu_select_click(MenuLayer *menu, MenuIndex *cell_index,
                              void *data) {
  uint16_t row = cell_index->row;
  if (s_name_count > 0 && row < (uint16_t)s_name_count) {
    open_detail((int)row);
  } else {
    start_sync("Syncing recipes...", false);
  }
}

static void list_window_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(root);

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

  /* Sync-status toast, centered, hidden until needed. */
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
    rebuild_name_index();
    APP_LOG(APP_LOG_LEVEL_INFO, "loaded %d stored recipes", s_name_count);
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
  if (s_name_count == 0) {
    start_sync("Loading recipes...", true);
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
  cancel_retry_timer();
  /* window_stack_pop() does not destroy windows; the app owns them. */
  if (s_detail_window) {
    window_destroy(s_detail_window); /* fires unload -> layers freed */
    s_detail_window = NULL;
  }
  if (s_list_window) {
    window_destroy(s_list_window); /* fires unload -> layers freed */
    s_list_window = NULL;
  }
}

int main(void) {
  prv_init();
  APP_LOG(APP_LOG_LEVEL_INFO, "Jigger up: %d recipes stored", s_name_count);
  app_event_loop();
  prv_deinit();
}