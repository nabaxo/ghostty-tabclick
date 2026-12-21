// ghostty-tabclick: LD_PRELOAD shim for Ghostty (GTK).
// - Double-clicking empty space in the tab bar opens a new tab instead of
//   maximizing the window.
// - Adds a "+" (new tab) button at the end of the tab bar.
// - Mouse wheel over the tab bar switches tabs (GHOSTTY_TABCLICK_SCROLL=0
//   turns this off).
// - Closing the selected tab goes back to the previously used tab
//   (GHOSTTY_TABCLICK_LAST_USED=0 turns this off).
//
// How: intercepts gtk_window_present(). When a Ghostty window is presented,
// finds its AdwTabBar (CSS name "tabbar") and adds a capture-phase click
// gesture. A double-click that doesn't land on a tab or a button runs
// Ghostty's own "win.new-tab" action and claims the event, so the
// GtkWindowHandle underneath never sees it (no maximize).
//
// No GTK headers needed: the few functions used are declared below and
// resolved at runtime from the GTK that Ghostty already has loaded.
//
// Build: ./build.sh  Install: ./install.sh  (see README.md)

#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <stdio.h>

typedef void GtkWidget;
typedef void GtkGesture;
typedef int gboolean;

// Enum values from GTK 4 headers
#define GTK_PHASE_CAPTURE 1
#define GTK_EVENT_SEQUENCE_CLAIMED 1
#define GTK_PICK_DEFAULT 0
#define GTK_EVENT_CONTROLLER_SCROLL_VERTICAL 1
#define GTK_EVENT_CONTROLLER_SCROLL_DISCRETE 4
#define GDK_SCROLL_UNIT_WHEEL 0

extern GtkGesture *gtk_gesture_click_new(void);
extern void gtk_gesture_single_set_button(GtkGesture *, unsigned int);
extern void gtk_event_controller_set_propagation_phase(void *, int);
extern void gtk_widget_add_controller(GtkWidget *, void *);
extern GtkWidget *gtk_event_controller_get_widget(void *);
extern GtkWidget *gtk_widget_pick(GtkWidget *, double, double, int);
extern GtkWidget *gtk_widget_get_parent(GtkWidget *);
extern GtkWidget *gtk_widget_get_first_child(GtkWidget *);
extern GtkWidget *gtk_widget_get_next_sibling(GtkWidget *);
extern const char *gtk_widget_get_css_name(GtkWidget *);
extern gboolean gtk_widget_activate_action(GtkWidget *, const char *, const char *, ...);
extern gboolean gtk_gesture_set_state(GtkGesture *, int);
extern unsigned long g_signal_connect_data(void *, const char *, void *, void *, void *, int);
extern void *g_object_get_data(void *, const char *);
extern void g_object_set_data(void *, const char *, void *);
extern GtkWidget *gtk_button_new_from_icon_name(const char *);
extern void gtk_actionable_set_action_name(GtkWidget *, const char *);
extern void gtk_widget_set_tooltip_text(GtkWidget *, const char *);
extern void gtk_widget_add_css_class(GtkWidget *, const char *);
extern GtkWidget *adw_tab_bar_get_end_action_widget(GtkWidget *);
extern void adw_tab_bar_set_end_action_widget(GtkWidget *, GtkWidget *);
extern GtkWidget *gtk_box_new(int, int);
extern void gtk_box_append(GtkWidget *, GtkWidget *);
extern void *g_object_ref(void *);
extern void g_object_unref(void *);
extern void *gtk_event_controller_scroll_new(int);
extern int gtk_event_controller_scroll_get_unit(void *);
extern void *adw_tab_bar_get_view(GtkWidget *);
extern gboolean adw_tab_view_select_next_page(void *);
extern gboolean adw_tab_view_select_previous_page(void *);
extern int adw_tab_view_get_n_pages(void *);
extern void *adw_tab_view_get_nth_page(void *, int);
extern void adw_tab_view_set_selected_page(void *, void *);
extern void *adw_tab_view_get_selected_page(void *);
extern void g_object_set_data_full(void *, const char *, void *, void (*)(void *));
extern unsigned int g_idle_add(int (*)(void *), void *);
#define GTK_ORIENTATION_HORIZONTAL 0

static const char *MARK = "ghostty-tabclick";
static int enabled = 0;
static int debug = 0; // GHOSTTY_TABCLICK_DEBUG=1 -> log to stderr
static int scroll_tabs = 1; // GHOSTTY_TABCLICK_SCROLL=0 -> off
static int last_used = 1; // GHOSTTY_TABCLICK_LAST_USED=0 -> off

static int css_is(GtkWidget *w, const char *name) {
    const char *css = gtk_widget_get_css_name(w);
    return css && strcmp(css, name) == 0;
}

static void on_pressed(GtkGesture *gesture, int n_press, double x, double y, void *data) {
    (void)data;
    if (n_press != 2) return;

    GtkWidget *tabbar = gtk_event_controller_get_widget(gesture);
    GtkWidget *hit = gtk_widget_pick(tabbar, x, y, GTK_PICK_DEFAULT);

    // Leave clicks on tabs and buttons (close, +, etc.) alone.
    for (GtkWidget *w = hit; w && w != tabbar; w = gtk_widget_get_parent(w)) {
        if (css_is(w, "tab") || css_is(w, "button")) return;
    }

    gtk_gesture_set_state(gesture, GTK_EVENT_SEQUENCE_CLAIMED);
    gboolean ok = gtk_widget_activate_action(tabbar, "win.new-tab", NULL);
    if (debug) fprintf(stderr, "ghostty-tabclick: double-click -> win.new-tab (%s)\n", ok ? "ok" : "failed");
}

// Mouse wheel over the tab bar: down -> next tab, up -> previous tab,
// wrapping around at either end.
// Touchpad scrolling (not wheel units) is left to GTK/Ghostty.
static gboolean on_scroll(void *controller, double dx, double dy, void *data) {
    (void)dx; (void)data;
    if (gtk_event_controller_scroll_get_unit(controller) != GDK_SCROLL_UNIT_WHEEL) return 0;
    if (dy == 0) return 0;

    GtkWidget *tabbar = gtk_event_controller_get_widget(controller);
    void *view = adw_tab_bar_get_view(tabbar);
    if (!view) return 0;

    gboolean moved = dy > 0 ? adw_tab_view_select_next_page(view)
                            : adw_tab_view_select_previous_page(view);
    if (!moved) {
        int n = adw_tab_view_get_n_pages(view);
        if (n > 1) adw_tab_view_set_selected_page(view, adw_tab_view_get_nth_page(view, dy > 0 ? 0 : n - 1));
    }
    if (debug) fprintf(stderr, "ghostty-tabclick: wheel %s (%s)\n", dy > 0 ? "next" : "previous", moved ? "moved" : "wrapped");
    return 1;
}

// Closing the selected tab: go back to the previously used tab instead of
// the neighbour libadwaita picks.
//
// libadwaita's detach_page() first selects a neighbour of the closing tab
// (notify::selected-page), then emits page-detached, all within one event.
// So: on every selection change, remember the old tab and a snapshot of the
// history, and forget both once the main loop is idle. If page-detached
// fires for that old tab before then, the change was libadwaita's automatic
// pick: restore the history and select the tab used before the closed one.
#define HISTORY_MAX 64
typedef struct {
    void *history[HISTORY_MAX]; // most recently used tab first
    int n;
    void *selected;
    void *pending_old; // tab deselected in the current event, or NULL
    void *saved[HISTORY_MAX]; // history before that change
    int saved_n;
    int idle_queued;
} TabHistory;

static const char *HISTORY_KEY = "ghostty-tabclick-history";

static void history_remove(void **list, int *n, void *page) {
    for (int i = 0; i < *n; i++) {
        if (list[i] != page) continue;
        memmove(&list[i], &list[i + 1], (size_t)(*n - i - 1) * sizeof(void *));
        (*n)--;
        return;
    }
}

static void history_push_front(TabHistory *h, void *page) {
    history_remove(h->history, &h->n, page);
    if (h->n == HISTORY_MAX) h->n--;
    memmove(&h->history[1], &h->history[0], (size_t)h->n * sizeof(void *));
    h->history[0] = page;
    h->n++;
}

// Runs once the current event is done. Holds a ref on the view so the
// TabHistory (owned by the view) is still alive.
static int on_history_idle(void *view) {
    TabHistory *h = g_object_get_data(view, HISTORY_KEY);
    if (h) {
        h->pending_old = NULL;
        h->idle_queued = 0;
    }
    g_object_unref(view);
    return 0; // run once
}

static void on_selected_page(void *view, void *pspec, void *data) {
    (void)pspec;
    TabHistory *h = data;
    void *cur = adw_tab_view_get_selected_page(view);
    if (cur == h->selected) return;

    if (h->selected) {
        h->pending_old = h->selected;
        memcpy(h->saved, h->history, sizeof(h->history));
        h->saved_n = h->n;
        if (!h->idle_queued) {
            h->idle_queued = 1;
            g_idle_add(on_history_idle, g_object_ref(view));
        }
    }
    h->selected = cur;
    if (cur) history_push_front(h, cur);
}

static void on_page_detached(void *view, void *page, int position, void *data) {
    (void)position;
    TabHistory *h = data;
    int auto_picked = page == h->pending_old;
    h->pending_old = NULL;

    if (!auto_picked) {
        history_remove(h->history, &h->n, page);
        return;
    }

    // Undo libadwaita's pick: history as it was before, minus the closed tab.
    memcpy(h->history, h->saved, sizeof(h->history));
    h->n = h->saved_n;
    history_remove(h->history, &h->n, page);
    if (h->n == 0) return;

    void *target = h->history[0];
    if (target != adw_tab_view_get_selected_page(view)) adw_tab_view_set_selected_page(view, target);
    if (debug) fprintf(stderr, "ghostty-tabclick: closed selected tab -> previously used tab\n");
}

static void track_history(GtkWidget *tabbar) {
    void *view = adw_tab_bar_get_view(tabbar);
    if (!view || g_object_get_data(view, HISTORY_KEY)) return;

    TabHistory *h = calloc(1, sizeof(*h));
    if (!h) return;
    g_object_set_data_full(view, HISTORY_KEY, h, free);

    // Seed with the current tab; the rest fill in as tabs get used.
    h->selected = adw_tab_view_get_selected_page(view);
    if (h->selected) history_push_front(h, h->selected);

    g_signal_connect_data(view, "notify::selected-page", (void *)on_selected_page, h, NULL, 0);
    g_signal_connect_data(view, "page-detached", (void *)on_page_detached, h, NULL, 0);
}

static void attach(GtkWidget *tabbar) {
    if (g_object_get_data(tabbar, MARK)) return;
    g_object_set_data(tabbar, MARK, (void *)1);

    GtkGesture *click = gtk_gesture_click_new();
    gtk_gesture_single_set_button(click, 1);
    gtk_event_controller_set_propagation_phase(click, GTK_PHASE_CAPTURE);
    g_signal_connect_data(click, "pressed", (void *)on_pressed, NULL, NULL, 0);
    gtk_widget_add_controller(tabbar, click);

    if (scroll_tabs) {
        void *scroll = gtk_event_controller_scroll_new(
            GTK_EVENT_CONTROLLER_SCROLL_VERTICAL | GTK_EVENT_CONTROLLER_SCROLL_DISCRETE);
        gtk_event_controller_set_propagation_phase(scroll, GTK_PHASE_CAPTURE);
        g_signal_connect_data(scroll, "scroll", (void *)on_scroll, NULL, NULL, 0);
        gtk_widget_add_controller(tabbar, scroll);
    }

    if (last_used) track_history(tabbar);

    // "+" button at the end of the tab bar. Ghostty already puts its own
    // (usually hidden) box of controls in that slot, so wrap both in a new
    // box: [+][ghostty's box]. Style it via the "ghostty-tabclick-new" class.
    GtkWidget *plus = gtk_button_new_from_icon_name("list-add-symbolic");
    gtk_widget_add_css_class(plus, "flat");
    gtk_widget_add_css_class(plus, "ghostty-tabclick-new");
    gtk_widget_set_tooltip_text(plus, "New Tab");
    gtk_actionable_set_action_name(plus, "win.new-tab");

    GtkWidget *wrap = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_box_append(wrap, plus);

    GtkWidget *existing = adw_tab_bar_get_end_action_widget(tabbar);
    if (existing) {
        g_object_ref(existing);
        adw_tab_bar_set_end_action_widget(tabbar, NULL);
        gtk_box_append(wrap, existing);
        g_object_unref(existing);
    }
    adw_tab_bar_set_end_action_widget(tabbar, wrap);

    if (debug) fprintf(stderr, "ghostty-tabclick: attached to tab bar %p\n", tabbar);
}

static void find_tabbars(GtkWidget *w) {
    if (css_is(w, "tabbar")) {
        attach(w);
        return;
    }
    for (GtkWidget *c = gtk_widget_get_first_child(w); c; c = gtk_widget_get_next_sibling(c)) {
        find_tabbars(c);
    }
}

void gtk_window_present(GtkWidget *window) {
    static void (*real)(GtkWidget *) = NULL;
    if (!real) real = (void (*)(GtkWidget *))dlsym(RTLD_NEXT, "gtk_window_present");

    if (enabled) find_tabbars(window);
    real(window);
}

// Drop ourselves from LD_PRELOAD so shells and programs started inside
// Ghostty don't inherit this library.
static void strip_from_ld_preload(void) {
    const char *cur = getenv("LD_PRELOAD");
    if (!cur) return;

    char *copy = strdup(cur);
    char *out = calloc(strlen(cur) + 1, 1);
    if (!copy || !out) { free(copy); free(out); return; }

    for (char *tok = strtok(copy, ": "); tok; tok = strtok(NULL, ": ")) {
        if (strstr(tok, "ghostty-tabclick")) continue;
        if (*out) strcat(out, ":");
        strcat(out, tok);
    }
    if (*out) setenv("LD_PRELOAD", out, 1);
    else unsetenv("LD_PRELOAD");

    free(copy);
    free(out);
}

__attribute__((constructor)) static void init(void) {
    strip_from_ld_preload();

    // Only act inside Ghostty itself.
    char exe[4096];
    ssize_t n = readlink("/proc/self/exe", exe, sizeof(exe) - 1);
    if (n <= 0) return;
    exe[n] = '\0';
    const char *base = strrchr(exe, '/');
    base = base ? base + 1 : exe;
    enabled = strcmp(base, "ghostty") == 0;
    debug = getenv("GHOSTTY_TABCLICK_DEBUG") != NULL;
    const char *scroll = getenv("GHOSTTY_TABCLICK_SCROLL");
    scroll_tabs = !(scroll && strcmp(scroll, "0") == 0);
    const char *lu = getenv("GHOSTTY_TABCLICK_LAST_USED");
    last_used = !(lu && strcmp(lu, "0") == 0);
}
