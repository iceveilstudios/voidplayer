#include <gtk/gtk.h>
#include "void_engine.h"

typedef struct {
    GtkWidget *window;
    GtkWidget *playlist;
    GtkWidget *count_label;
    GtkWidget *delete_mode_button;
    GtkWidget *confirm_button;
    GtkWidget *sidebar;
    GtkWidget *theme_dropdown;
    GtkWidget *cover;
    GtkWidget *play_button;
    GtkWidget *previous_button;
    GtkWidget *next_button;
    GtkWidget *track_title;
    GtkWidget *progress;
    GtkWidget *elapsed_label;
    GtkWidget *duration_label;
    GtkWidget *volume;
    ve_context *engine;
    GPtrArray *tracks;
    int current_index;
    guint tick_source;
    gboolean seeking;
    guint track_count;
    gboolean selection_mode;
} AppState;

static void show_playback_error(AppState *state)
{
    GtkAlertDialog *dialog = gtk_alert_dialog_new("Não foi possível reproduzir esta música.");
    gtk_alert_dialog_set_detail(dialog, ve_get_last_error(state->engine));
    gtk_alert_dialog_show(dialog, GTK_WINDOW(state->window));
    g_object_unref(dialog);
}

static gboolean play_track(AppState *state, int index)
{
    if (!state->engine || index < 0 || (guint)index >= state->tracks->len)
        return FALSE;

    const char *path = g_ptr_array_index(state->tracks, (guint)index);
    if (!ve_load(state->engine, path) || !ve_play(state->engine)) {
        show_playback_error(state);
        gtk_button_set_label(GTK_BUTTON(state->play_button), "▶");
        return FALSE;
    }

    state->current_index = index;
    ve_queue_set_current(state->engine, index);
    char *base = g_path_get_basename(path);
    gtk_label_set_text(GTK_LABEL(state->track_title), base);
    g_free(base);
    gtk_button_set_label(GTK_BUTTON(state->play_button), "Ⅱ");
    gtk_widget_set_sensitive(state->play_button, TRUE);
    gtk_widget_set_sensitive(state->progress, TRUE);
    gtk_widget_queue_draw(state->playlist);
    return TRUE;
}

static void play_previous(AppState *state)
{
    if (!state->engine || state->tracks->len == 0) return;

    int old_index = state->current_index;
    int index = ve_queue_previous(state->engine);
    if (index >= 0 && !play_track(state, index))
        ve_queue_set_current(state->engine, old_index);
}

static void play_next(AppState *state)
{
    if (!state->engine || state->tracks->len == 0) return;

    int old_index = state->current_index;
    int index = ve_queue_next(state->engine, 0);
    if (index >= 0 && !play_track(state, index))
        ve_queue_set_current(state->engine, old_index);
}

static gboolean update_playback(gpointer data)
{
    AppState *state = data;
    if (!state->engine) return G_SOURCE_CONTINUE;
    if (ve_is_at_end(state->engine)) {
        int old_index = state->current_index;
        int next_index = ve_queue_next(state->engine, 1);
        if (next_index >= 0) {
            if (!play_track(state, next_index))
                ve_queue_set_current(state->engine, old_index);
        } else {
            /* Fim da fila com repetição desligada: mantém a faixa atual parada. */
            gtk_button_set_label(GTK_BUTTON(state->play_button), "▶");
        }
        return G_SOURCE_CONTINUE;
    }
    guint64 pos = ve_get_position_ms(state->engine);
    guint64 duration = ve_get_duration_ms(state->engine);
    if (!state->seeking && duration > 0)
        gtk_range_set_value(GTK_RANGE(state->progress), (double)pos / (double)duration * 1000.0);
    char current[32], total[32];
    g_snprintf(current, sizeof(current), "%02u:%02u", (guint)(pos / 60000), (guint)((pos / 1000) % 60));
    g_snprintf(total, sizeof(total), "%02u:%02u", (guint)(duration / 60000), (guint)((duration / 1000) % 60));
    gtk_label_set_text(GTK_LABEL(state->elapsed_label), current);
    gtk_label_set_text(GTK_LABEL(state->duration_label), total);
    if (ve_get_state(state->engine) == 0)
        gtk_button_set_label(GTK_BUTTON(state->play_button), "▶");
    return G_SOURCE_CONTINUE;
}

static void on_play_clicked(GtkButton *button, gpointer data)
{
    (void)button;
    AppState *state = data;
    if (state->current_index < 0) {
        if (state->tracks->len) play_track(state, 0);
        return;
    }
    if (ve_get_state(state->engine) == 1) {
        ve_pause(state->engine);
        if (ve_get_state(state->engine) == 2)
            gtk_button_set_label(GTK_BUTTON(state->play_button), "▶");
    } else if (ve_play(state->engine)) {
        gtk_button_set_label(GTK_BUTTON(state->play_button), "Ⅱ");
    } else {
        show_playback_error(state);
        gtk_button_set_label(GTK_BUTTON(state->play_button), "▶");
    }
}

static void on_seek(GtkRange *range, gpointer data)
{
    AppState *state = data;
    if (state->seeking || !state->engine) return;
    guint64 duration = ve_get_duration_ms(state->engine);
    if (duration) ve_set_position_ms(state->engine,
        (guint64)(gtk_range_get_value(range) / 1000.0 * (double)duration));
}

static void on_volume_changed(GtkRange *range, gpointer data)
{
    AppState *state = data;
    if (state->engine) ve_set_volume(state->engine,
        (float)(gtk_range_get_value(range) / 100.0));
}

static void on_track_activated(GtkListBox *box, GtkListBoxRow *row, gpointer data)
{
    (void)box;
    play_track(data, gtk_list_box_row_get_index(row));
}

static void on_previous_clicked(GtkButton *button, gpointer data)
{
    (void)button;
    play_previous(data);
}

static void on_next_clicked(GtkButton *button, gpointer data)
{
    (void)button;
    play_next(data);
}

static void update_track_count(AppState *state)
{
    char text[48];
    g_snprintf(text, sizeof(text), "%u MÚSICA%s",
               state->track_count, state->track_count == 1 ? "" : "S");
    gtk_label_set_text(GTK_LABEL(state->count_label), text);
}

static void update_selection_mode(AppState *state)
{
    GtkWidget *row = gtk_widget_get_first_child(state->playlist);
    while (row != NULL) {
        GtkWidget *check = g_object_get_data(G_OBJECT(row), "track-check");
        if (check != NULL)
            gtk_widget_set_visible(check, state->selection_mode);
        row = gtk_widget_get_next_sibling(row);
    }

    gtk_button_set_label(GTK_BUTTON(state->delete_mode_button),
        state->selection_mode ? "CANCELAR SELEÇÃO" : "⊖  EXCLUIR MÚSICAS");
    gtk_widget_set_visible(state->confirm_button, state->selection_mode);
}

static void remove_selected_tracks(AppState *state)
{
    GtkWidget *row = gtk_widget_get_first_child(state->playlist);
    while (row != NULL) {
        GtkWidget *next = gtk_widget_get_next_sibling(row);
        GtkWidget *check = g_object_get_data(G_OBJECT(row), "track-check");
        if (check != NULL &&
            gtk_check_button_get_active(GTK_CHECK_BUTTON(check))) {
            guint idx = (guint)gtk_list_box_row_get_index(GTK_LIST_BOX_ROW(row));
            gtk_list_box_remove(GTK_LIST_BOX(state->playlist), row);
            if (state->track_count > 0)
                state->track_count--;
            if (idx < state->tracks->len) g_ptr_array_remove_index(state->tracks, idx);
        }
        row = next;
    }
    update_track_count(state);
    if (state->engine) {
        ve_stop(state->engine);
        ve_queue_clear(state->engine);
        for (guint i = 0; i < state->tracks->len; i++)
            ve_queue_add(state->engine, g_ptr_array_index(state->tracks, i));
        state->current_index = -1;
    }
    state->selection_mode = FALSE;
    update_selection_mode(state);
}

static void on_confirm_response(GObject *source, GAsyncResult *result, gpointer data)
{
    AppState *state = data;
    GError *error = NULL;
    int response = gtk_alert_dialog_choose_finish(GTK_ALERT_DIALOG(source), result, &error);
    if (error != NULL) {
        g_warning("Falha ao confirmar exclusão: %s", error->message);
        g_error_free(error);
        return;
    }
    if (response == 0)
        remove_selected_tracks(state);
}

static void on_confirm_delete(GtkButton *button, gpointer data)
{
    (void)button;
    AppState *state = data;
    GtkAlertDialog *dialog = gtk_alert_dialog_new(
        "Deseja realmente remover as músicas selecionadas da lista?");
    gtk_alert_dialog_set_detail(dialog,
        "Os arquivos originais no computador não serão apagados.");
    const char *buttons[] = {"Remover", "Cancelar", NULL};
    gtk_alert_dialog_set_buttons(dialog, buttons);
    gtk_alert_dialog_set_cancel_button(dialog, 1);
    gtk_alert_dialog_set_default_button(dialog, 1);
    gtk_alert_dialog_choose(dialog, GTK_WINDOW(state->window), NULL,
                            on_confirm_response, state);
    g_object_unref(dialog);
}

static void on_toggle_delete_mode(GtkButton *button, gpointer data)
{
    (void)button;
    AppState *state = data;
    state->selection_mode = !state->selection_mode;
    update_selection_mode(state);
}

static void add_track(AppState *state, const char *path)
{
    GtkWidget *row = gtk_list_box_row_new();
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 9);
    GtkWidget *check = gtk_check_button_new();
    GtkWidget *artwork = gtk_image_new_from_icon_name("audio-x-generic-symbolic");
    GtkWidget *label = gtk_label_new(NULL);
    gtk_image_set_pixel_size(GTK_IMAGE(artwork), 26);
    gtk_widget_add_css_class(artwork, "track-art");
    char *basename = g_path_get_basename(path);

    gtk_widget_add_css_class(row, "track-row");
    gtk_widget_add_css_class(label, "track-title");
    gtk_label_set_text(GTK_LABEL(label), basename);
    gtk_label_set_xalign(GTK_LABEL(label), 0.0f);
    gtk_label_set_ellipsize(GTK_LABEL(label), PANGO_ELLIPSIZE_END);
    gtk_widget_set_hexpand(label, TRUE);
    gtk_widget_set_visible(check, state->selection_mode);
    gtk_box_append(GTK_BOX(box), check);
    gtk_box_append(GTK_BOX(box), artwork);
    gtk_box_append(GTK_BOX(box), label);
    gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(row), box);
    g_object_set_data(G_OBJECT(row), "track-check", check);
    g_object_set_data_full(G_OBJECT(row), "track-path", g_strdup(path), g_free);
    gtk_list_box_append(GTK_LIST_BOX(state->playlist), row);

    state->track_count++;
    g_ptr_array_add(state->tracks, g_strdup(path));
    if (state->engine) ve_queue_add(state->engine, path);
    update_track_count(state);
    gtk_widget_set_sensitive(state->play_button, TRUE);
    gtk_widget_set_sensitive(state->previous_button, TRUE);
    gtk_widget_set_sensitive(state->next_button, TRUE);
    g_free(basename);
}

static void on_file_chooser_response(GtkNativeDialog *dialog, int response, gpointer data)
{
    AppState *state = data;
    if (response == GTK_RESPONSE_ACCEPT) {
        GListModel *files = gtk_file_chooser_get_files(GTK_FILE_CHOOSER(dialog));
        guint length = g_list_model_get_n_items(files);
        for (guint i = 0; i < length; i++) {
            GFile *file = g_list_model_get_item(files, i);
            char *path = g_file_get_path(file);
            if (path != NULL) {
                add_track(state, path);
                g_free(path);
            }
            g_object_unref(file);
        }
        g_object_unref(files);
    }
    g_object_unref(dialog);
}

static void on_add_files(GtkButton *button, gpointer data)
{
    (void)button;
    AppState *state = data;
    GtkFileChooserNative *chooser = gtk_file_chooser_native_new(
        "Adicionar músicas", GTK_WINDOW(state->window),
        GTK_FILE_CHOOSER_ACTION_OPEN, "Adicionar", "Cancelar");
    gtk_file_chooser_set_select_multiple(GTK_FILE_CHOOSER(chooser), TRUE);

    GtkFileFilter *filter = gtk_file_filter_new();
    gtk_file_filter_set_name(filter, "Arquivos de áudio");
    gtk_file_filter_add_mime_type(filter, "audio/*");
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(chooser), filter);

    g_signal_connect(chooser, "response",
                     G_CALLBACK(on_file_chooser_response), state);
    gtk_native_dialog_show(GTK_NATIVE_DIALOG(chooser));
}

static void on_toggle_sidebar(GtkButton *button, gpointer data)
{
    (void)button;
    AppState *state = data;
    gboolean visible = !gtk_widget_get_visible(state->sidebar);
    gtk_widget_set_visible(state->sidebar, visible);
    gtk_widget_set_size_request(state->cover, visible ? 410 : 520, visible ? 410 : 520);
}

static void on_theme_changed(GObject *object, GParamSpec *pspec, gpointer data)
{
    (void)pspec;
    AppState *state = data;
    const char *classes[] = {"dark-blue", "dark-red", "light-blue", "light-red"};
    guint selected = gtk_drop_down_get_selected(GTK_DROP_DOWN(object));
    for (guint i = 0; i < G_N_ELEMENTS(classes); i++)
        gtk_widget_remove_css_class(state->window, classes[i]);
    if (selected < G_N_ELEMENTS(classes))
        gtk_widget_add_css_class(state->window, classes[selected]);
}

static GtkWidget *make_button(const char *label, const char *tooltip)
{
    GtkWidget *button = gtk_button_new_with_label(label);
    gtk_widget_set_tooltip_text(button, tooltip);
    return button;
}

static void build_ui(AppState *state)
{
    GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_add_css_class(root, "root-shell");
    gtk_window_set_child(GTK_WINDOW(state->window), root);

    GtkWidget *header = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_widget_add_css_class(header, "header");
    GtkWidget *brand = gtk_label_new("VOID PLAYER");
    gtk_widget_add_css_class(brand, "brand");
    gtk_box_append(GTK_BOX(header), brand);

    GtkWidget *spacer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_hexpand(spacer, TRUE);
    gtk_box_append(GTK_BOX(header), spacer);

    const char *themes[] = {
        "AZUL ESCURO", "VERMELHO ESCURO", "AZUL CLARO", "VERMELHO CLARO", NULL
    };
    state->theme_dropdown = gtk_drop_down_new_from_strings(themes);
    gtk_drop_down_set_selected(GTK_DROP_DOWN(state->theme_dropdown), 0);
    g_signal_connect(state->theme_dropdown, "notify::selected",
                     G_CALLBACK(on_theme_changed), state);
    gtk_box_append(GTK_BOX(header), state->theme_dropdown);

    GtkWidget *sidebar_toggle = make_button("☷", "Mostrar / ocultar lista de reprodução");
    g_signal_connect(sidebar_toggle, "clicked", G_CALLBACK(on_toggle_sidebar), state);
    gtk_box_append(GTK_BOX(header), sidebar_toggle);

    GtkWidget *version = gtk_label_new("0.6.0 DEV");
    gtk_widget_add_css_class(version, "muted");
    gtk_box_append(GTK_BOX(header), version);
    gtk_box_append(GTK_BOX(root), header);
    gtk_box_append(GTK_BOX(root), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));

    GtkWidget *content = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 20);
    gtk_widget_set_vexpand(content, TRUE);
    gtk_widget_add_css_class(content, "content");
    gtk_box_append(GTK_BOX(root), content);

    state->sidebar = gtk_box_new(GTK_ORIENTATION_VERTICAL, 9);
    gtk_widget_set_size_request(state->sidebar, 300, -1);
    gtk_widget_add_css_class(state->sidebar, "sidebar");
    gtk_box_append(GTK_BOX(content), state->sidebar);

    GtkWidget *list_header = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *list_title = gtk_label_new("LISTA DE REPRODUÇÃO");
    gtk_widget_add_css_class(list_title, "section-title");
    gtk_widget_set_halign(list_title, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(list_header), list_title);
    GtkWidget *list_spacer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_hexpand(list_spacer, TRUE);
    gtk_box_append(GTK_BOX(list_header), list_spacer);
    state->count_label = gtk_label_new("0 MÚSICAS");
    gtk_widget_add_css_class(state->count_label, "muted");
    gtk_box_append(GTK_BOX(list_header), state->count_label);
    gtk_box_append(GTK_BOX(state->sidebar), list_header);

    GtkWidget *search = gtk_search_entry_new();
    gtk_widget_add_css_class(search, "search-entry");
    gtk_box_append(GTK_BOX(state->sidebar), search);

    GtkWidget *scroller = gtk_scrolled_window_new();
    gtk_widget_set_vexpand(scroller, TRUE);
    gtk_widget_add_css_class(scroller, "panel");
    state->playlist = gtk_list_box_new();
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(state->playlist), GTK_SELECTION_NONE);
    g_signal_connect(state->playlist, "row-activated", G_CALLBACK(on_track_activated), state);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroller), state->playlist);
    gtk_box_append(GTK_BOX(state->sidebar), scroller);

    GtkWidget *add_button = make_button("＋  ADICIONAR MÚSICAS", "Adicionar arquivos de áudio");
    gtk_widget_add_css_class(add_button, "add-button");
    g_signal_connect(add_button, "clicked", G_CALLBACK(on_add_files), state);
    gtk_box_append(GTK_BOX(state->sidebar), add_button);

    GtkWidget *delete_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    state->delete_mode_button = make_button("⊖  EXCLUIR MÚSICAS", "Ativar seleção de músicas para remover");
    state->confirm_button = make_button("CONFIRMAR EXCLUSÃO", "Confirmar remoção das músicas marcadas");
    gtk_widget_add_css_class(state->confirm_button, "suggested-action");
    gtk_widget_set_visible(state->confirm_button, FALSE);
    gtk_widget_set_hexpand(state->delete_mode_button, TRUE);
    gtk_widget_set_hexpand(state->confirm_button, TRUE);
    g_signal_connect(state->delete_mode_button, "clicked",
                     G_CALLBACK(on_toggle_delete_mode), state);
    g_signal_connect(state->confirm_button, "clicked",
                     G_CALLBACK(on_confirm_delete), state);
    gtk_box_append(GTK_BOX(delete_row), state->delete_mode_button);
    gtk_box_append(GTK_BOX(delete_row), state->confirm_button);
    gtk_box_append(GTK_BOX(state->sidebar), delete_row);

    GtkWidget *player = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_set_hexpand(player, TRUE);
    gtk_widget_set_vexpand(player, TRUE);
    gtk_box_append(GTK_BOX(content), player);

    GtkWidget *top_spacer = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_vexpand(top_spacer, TRUE);
    gtk_box_append(GTK_BOX(player), top_spacer);

    state->cover = gtk_label_new("SEM CAPA");
    gtk_widget_set_size_request(state->cover, 410, 410);
    gtk_widget_add_css_class(state->cover, "cover");
    gtk_widget_set_halign(state->cover, GTK_ALIGN_CENTER);
    gtk_box_append(GTK_BOX(player), state->cover);

    state->track_title = gtk_label_new("NENHUMA MÚSICA SELECIONADA");
    gtk_widget_add_css_class(state->track_title, "now-playing-title");
    gtk_widget_set_halign(state->track_title, GTK_ALIGN_CENTER);
    gtk_label_set_ellipsize(GTK_LABEL(state->track_title), PANGO_ELLIPSIZE_END);
    gtk_box_append(GTK_BOX(player), state->track_title);
    GtkWidget *subtitle = gtk_label_new("ADICIONE MÚSICAS À SUA LISTA");
    gtk_widget_add_css_class(subtitle, "muted");
    gtk_widget_set_halign(subtitle, GTK_ALIGN_CENTER);
    gtk_box_append(GTK_BOX(player), subtitle);

    state->progress = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0, 1000, 1);
    gtk_widget_set_sensitive(state->progress, FALSE);
    g_signal_connect(state->progress, "value-changed", G_CALLBACK(on_seek), state);
    gtk_box_append(GTK_BOX(player), state->progress);

    GtkWidget *time_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    state->elapsed_label = gtk_label_new("00:00");
    GtkWidget *time_spacer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_hexpand(time_spacer, TRUE);
    state->duration_label = gtk_label_new("00:00");
    gtk_widget_add_css_class(state->elapsed_label, "muted");
    gtk_widget_add_css_class(state->duration_label, "muted");
    gtk_box_append(GTK_BOX(time_row), state->elapsed_label);
    gtk_box_append(GTK_BOX(time_row), time_spacer);
    gtk_box_append(GTK_BOX(time_row), state->duration_label);
    gtk_box_append(GTK_BOX(player), time_row);

    GtkWidget *controls = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_set_halign(controls, GTK_ALIGN_CENTER);
    GtkWidget *shuffle = make_button("⤨", "Reprodução aleatória");
    state->previous_button = make_button("|◀", "Música anterior");
    g_signal_connect(state->previous_button, "clicked", G_CALLBACK(on_previous_clicked), state);
    state->play_button = make_button("▶", "Reproduzir / Pausar");
    state->next_button = make_button("▶|", "Próxima música");
    g_signal_connect(state->next_button, "clicked", G_CALLBACK(on_next_clicked), state);
    GtkWidget *repeat = make_button("↻", "Modo de repetição");
    gtk_widget_add_css_class(state->play_button, "play-button");
    g_signal_connect(state->play_button, "clicked", G_CALLBACK(on_play_clicked), state);
    gtk_widget_set_sensitive(shuffle, FALSE);
    gtk_widget_set_sensitive(state->previous_button, FALSE);
    gtk_widget_set_sensitive(state->play_button, FALSE);
    gtk_widget_set_sensitive(state->next_button, FALSE);
    gtk_widget_set_sensitive(repeat, FALSE);
    gtk_box_append(GTK_BOX(controls), shuffle);
    gtk_box_append(GTK_BOX(controls), state->previous_button);
    gtk_box_append(GTK_BOX(controls), state->play_button);
    gtk_box_append(GTK_BOX(controls), state->next_button);
    gtk_box_append(GTK_BOX(controls), repeat);
    gtk_box_append(GTK_BOX(player), controls);

    GtkWidget *volume_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *volume_label = gtk_label_new("VOLUME");
    gtk_widget_add_css_class(volume_label, "muted");
    GtkWidget *volume_spacer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_hexpand(volume_spacer, TRUE);
    state->volume = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0, 100, 1);
    gtk_range_set_value(GTK_RANGE(state->volume), 70);
    gtk_widget_set_size_request(state->volume, 180, -1);
    g_signal_connect(state->volume, "value-changed", G_CALLBACK(on_volume_changed), state);
    gtk_box_append(GTK_BOX(volume_row), volume_label);
    gtk_box_append(GTK_BOX(volume_row), volume_spacer);
    gtk_box_append(GTK_BOX(volume_row), state->volume);
    gtk_box_append(GTK_BOX(player), volume_row);

    GtkWidget *bottom_spacer = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_vexpand(bottom_spacer, TRUE);
    gtk_box_append(GTK_BOX(player), bottom_spacer);

    GtkWidget *footer = gtk_label_new("ICEVEIL STUDIOS");
    gtk_widget_add_css_class(footer, "footer");
    gtk_box_append(GTK_BOX(root), footer);
}

static void on_activate(GtkApplication *application, gpointer data)
{
    AppState *state = data;
    state->window = gtk_application_window_new(application);
    state->engine = ve_create();
    state->tracks = g_ptr_array_new_with_free_func(g_free);
    state->current_index = -1;
    gtk_window_set_title(GTK_WINDOW(state->window), "VOID PLAYER");
    gtk_window_set_default_size(GTK_WINDOW(state->window), 1180, 760);
    gtk_window_set_resizable(GTK_WINDOW(state->window), TRUE);
    build_ui(state);
    if (state->engine) {
        ve_set_volume(state->engine, 0.70f);
        state->tick_source = g_timeout_add(200, update_playback, state);
    }

    GtkCssProvider *provider = gtk_css_provider_new();
    const char *style_path = VOID_PLAYER_STYLE_PATH;
    if (!g_file_test(style_path, G_FILE_TEST_IS_REGULAR))
        style_path = "style.css";
    if (g_file_test(style_path, G_FILE_TEST_IS_REGULAR))
        gtk_css_provider_load_from_path(provider, style_path);
    gtk_style_context_add_provider_for_display(
        gtk_widget_get_display(state->window),
        GTK_STYLE_PROVIDER(provider),
        GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(provider);

    gtk_widget_add_css_class(state->window, "void-player");
    gtk_widget_add_css_class(state->window, "dark-blue");
    gtk_window_present(GTK_WINDOW(state->window));
}

int main(int argc, char **argv)
{
    GtkApplication *application = gtk_application_new(
        "studio.iceveil.voidplayer.native", G_APPLICATION_DEFAULT_FLAGS);
    AppState state = {0};
    g_signal_connect(application, "activate", G_CALLBACK(on_activate), &state);
    int status = g_application_run(G_APPLICATION(application), argc, argv);
    g_object_unref(application);
    if (state.tick_source) g_source_remove(state.tick_source);
    if (state.engine) ve_destroy(state.engine);
    if (state.tracks) g_ptr_array_unref(state.tracks);
    return status;
}
