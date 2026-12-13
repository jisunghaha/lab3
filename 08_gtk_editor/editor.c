/*
 * editor.c - GTK+3 를 이용한 간단한 텍스트 파일 편집기
 *   - 메뉴: 파일(새로 만들기/열기/저장/다른 이름으로 저장/종료), 편집(잘라내기/복사/붙여넣기/모두 선택)
 *   - 단축키: Ctrl+N, Ctrl+O, Ctrl+S, Ctrl+Shift+S, Ctrl+Q
 *   - 상태바: 현재 커서 위치(줄/칸), 변경 여부 표시
 *   - 수정된 상태에서 새 파일/열기/종료 시 저장 여부 확인
 *
 * usage: ./editor [파일명]
 * build: gcc -Wall -o editor editor.c `pkg-config --cflags --libs gtk+-3.0`
 */
#include <gtk/gtk.h>

typedef struct {
    GtkWidget *window;
    GtkWidget *view;
    GtkTextBuffer *buffer;
    GtkWidget *status;
    gchar *filename;          /* NULL 이면 새 문서 */
} Editor;

static void update_title(Editor *ed)
{
    gboolean modified = gtk_text_buffer_get_modified(ed->buffer);
    gchar *base = ed->filename ? g_path_get_basename(ed->filename) : g_strdup("제목 없음");
    gchar *title = g_strdup_printf("%s%s - Lab3 Editor", modified ? "*" : "", base);
    gtk_window_set_title(GTK_WINDOW(ed->window), title);
    g_free(base);
    g_free(title);
}

static void update_status(Editor *ed)
{
    GtkTextIter it;
    gtk_text_buffer_get_iter_at_mark(ed->buffer, &it, gtk_text_buffer_get_insert(ed->buffer));
    gchar *msg = g_strdup_printf("  줄 %d, 칸 %d    |    %d 글자    |    %s",
                                 gtk_text_iter_get_line(&it) + 1,
                                 gtk_text_iter_get_line_offset(&it) + 1,
                                 gtk_text_buffer_get_char_count(ed->buffer),
                                 ed->filename ? ed->filename : "(새 문서)");
    gtk_statusbar_pop(GTK_STATUSBAR(ed->status), 0);
    gtk_statusbar_push(GTK_STATUSBAR(ed->status), 0, msg);
    g_free(msg);
}

static void show_error(Editor *ed, const char *msg)
{
    GtkWidget *d = gtk_message_dialog_new(GTK_WINDOW(ed->window), GTK_DIALOG_MODAL,
                                          GTK_MESSAGE_ERROR, GTK_BUTTONS_CLOSE, "%s", msg);
    gtk_dialog_run(GTK_DIALOG(d));
    gtk_widget_destroy(d);
}

static gboolean load_file(Editor *ed, const char *path)
{
    gchar *text;
    gsize len;
    GError *err = NULL;
    if (!g_file_get_contents(path, &text, &len, &err)) {
        show_error(ed, err->message);
        g_error_free(err);
        return FALSE;
    }
    gtk_text_buffer_set_text(ed->buffer, text, len);
    gtk_text_buffer_set_modified(ed->buffer, FALSE);
    g_free(text);
    g_free(ed->filename);
    ed->filename = g_strdup(path);
    update_title(ed);
    update_status(ed);
    return TRUE;
}

static gboolean write_file(Editor *ed, const char *path)
{
    GtkTextIter s, e;
    GError *err = NULL;
    gtk_text_buffer_get_bounds(ed->buffer, &s, &e);
    gchar *text = gtk_text_buffer_get_text(ed->buffer, &s, &e, FALSE);
    gboolean ok = g_file_set_contents(path, text, -1, &err);
    g_free(text);
    if (!ok) {
        show_error(ed, err->message);
        g_error_free(err);
        return FALSE;
    }
    if (path != ed->filename) {
        g_free(ed->filename);
        ed->filename = g_strdup(path);
    }
    gtk_text_buffer_set_modified(ed->buffer, FALSE);
    update_title(ed);
    update_status(ed);
    return TRUE;
}

static gboolean save_as(Editor *ed)
{
    GtkWidget *dlg = gtk_file_chooser_dialog_new("다른 이름으로 저장", GTK_WINDOW(ed->window),
                                                 GTK_FILE_CHOOSER_ACTION_SAVE,
                                                 "_취소", GTK_RESPONSE_CANCEL,
                                                 "_저장", GTK_RESPONSE_ACCEPT, NULL);
    gtk_file_chooser_set_do_overwrite_confirmation(GTK_FILE_CHOOSER(dlg), TRUE);
    if (ed->filename) gtk_file_chooser_set_filename(GTK_FILE_CHOOSER(dlg), ed->filename);
    else gtk_file_chooser_set_current_name(GTK_FILE_CHOOSER(dlg), "untitled.txt");

    gboolean ok = FALSE;
    if (gtk_dialog_run(GTK_DIALOG(dlg)) == GTK_RESPONSE_ACCEPT) {
        gchar *path = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dlg));
        ok = write_file(ed, path);
        g_free(path);
    }
    gtk_widget_destroy(dlg);
    return ok;
}

static gboolean save(Editor *ed)
{
    return ed->filename ? write_file(ed, ed->filename) : save_as(ed);
}

/* 변경 내용이 있으면 저장 여부를 묻는다. 계속 진행해도 되면 TRUE */
static gboolean confirm_discard(Editor *ed)
{
    if (!gtk_text_buffer_get_modified(ed->buffer)) return TRUE;
    GtkWidget *d = gtk_message_dialog_new(GTK_WINDOW(ed->window), GTK_DIALOG_MODAL,
                                          GTK_MESSAGE_WARNING, GTK_BUTTONS_NONE,
                                          "변경 내용을 저장하시겠습니까?");
    gtk_dialog_add_buttons(GTK_DIALOG(d), "저장 안 함", GTK_RESPONSE_NO,
                           "취소", GTK_RESPONSE_CANCEL, "저장", GTK_RESPONSE_YES, NULL);
    int r = gtk_dialog_run(GTK_DIALOG(d));
    gtk_widget_destroy(d);
    if (r == GTK_RESPONSE_YES) return save(ed);
    return r == GTK_RESPONSE_NO;
}

/* ---------- 메뉴 콜백 ---------- */
static void on_new(GtkWidget *w, Editor *ed)
{
    (void)w;
    if (!confirm_discard(ed)) return;
    gtk_text_buffer_set_text(ed->buffer, "", -1);
    gtk_text_buffer_set_modified(ed->buffer, FALSE);
    g_free(ed->filename);
    ed->filename = NULL;
    update_title(ed);
    update_status(ed);
}

static void on_open(GtkWidget *w, Editor *ed)
{
    (void)w;
    if (!confirm_discard(ed)) return;
    GtkWidget *dlg = gtk_file_chooser_dialog_new("파일 열기", GTK_WINDOW(ed->window),
                                                 GTK_FILE_CHOOSER_ACTION_OPEN,
                                                 "_취소", GTK_RESPONSE_CANCEL,
                                                 "_열기", GTK_RESPONSE_ACCEPT, NULL);
    if (gtk_dialog_run(GTK_DIALOG(dlg)) == GTK_RESPONSE_ACCEPT) {
        gchar *path = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dlg));
        load_file(ed, path);
        g_free(path);
    }
    gtk_widget_destroy(dlg);
}

static void on_save(GtkWidget *w, Editor *ed)    { (void)w; save(ed); }
static void on_save_as(GtkWidget *w, Editor *ed) { (void)w; save_as(ed); }

static void on_quit(GtkWidget *w, Editor *ed)
{
    (void)w;
    if (confirm_discard(ed)) gtk_main_quit();
}

static gboolean on_delete(GtkWidget *w, GdkEvent *e, Editor *ed)
{
    (void)w; (void)e;
    if (confirm_discard(ed)) { gtk_main_quit(); return FALSE; }
    return TRUE;                                   /* 창 닫기 취소 */
}

static void on_cut(GtkWidget *w, Editor *ed)
{
    (void)w;
    gtk_text_buffer_cut_clipboard(ed->buffer,
        gtk_clipboard_get(GDK_SELECTION_CLIPBOARD), TRUE);
}
static void on_copy(GtkWidget *w, Editor *ed)
{
    (void)w;
    gtk_text_buffer_copy_clipboard(ed->buffer, gtk_clipboard_get(GDK_SELECTION_CLIPBOARD));
}
static void on_paste(GtkWidget *w, Editor *ed)
{
    (void)w;
    gtk_text_buffer_paste_clipboard(ed->buffer,
        gtk_clipboard_get(GDK_SELECTION_CLIPBOARD), NULL, TRUE);
}
static void on_select_all(GtkWidget *w, Editor *ed)
{
    (void)w;
    GtkTextIter s, e;
    gtk_text_buffer_get_bounds(ed->buffer, &s, &e);
    gtk_text_buffer_select_range(ed->buffer, &s, &e);
}

static void on_changed(GtkTextBuffer *b, Editor *ed) { (void)b; update_title(ed); update_status(ed); }
static void on_mark_set(GtkTextBuffer *b, GtkTextIter *it, GtkTextMark *m, Editor *ed)
{
    (void)b; (void)it; (void)m;
    update_status(ed);
}

static GtkWidget *add_item(GtkWidget *menu, const char *label, GCallback cb, Editor *ed,
                           GtkAccelGroup *accel, guint key, GdkModifierType mods)
{
    GtkWidget *item = gtk_menu_item_new_with_mnemonic(label);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), item);
    g_signal_connect(item, "activate", cb, ed);
    if (key) gtk_widget_add_accelerator(item, "activate", accel, key, mods, GTK_ACCEL_VISIBLE);
    return item;
}

int main(int argc, char *argv[])
{
    gtk_init(&argc, &argv);
    Editor *ed = g_new0(Editor, 1);

    ed->window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_default_size(GTK_WINDOW(ed->window), 640, 440);
    g_signal_connect(ed->window, "delete-event", G_CALLBACK(on_delete), ed);

    GtkAccelGroup *accel = gtk_accel_group_new();
    gtk_window_add_accel_group(GTK_WINDOW(ed->window), accel);

    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_container_add(GTK_CONTAINER(ed->window), vbox);

    /* 메뉴바 */
    GtkWidget *menubar = gtk_menu_bar_new();
    GtkWidget *file_menu = gtk_menu_new(), *edit_menu = gtk_menu_new();
    GtkWidget *file_item = gtk_menu_item_new_with_mnemonic("_파일");
    GtkWidget *edit_item = gtk_menu_item_new_with_mnemonic("_편집");
    gtk_menu_item_set_submenu(GTK_MENU_ITEM(file_item), file_menu);
    gtk_menu_item_set_submenu(GTK_MENU_ITEM(edit_item), edit_menu);
    gtk_menu_shell_append(GTK_MENU_SHELL(menubar), file_item);
    gtk_menu_shell_append(GTK_MENU_SHELL(menubar), edit_item);

    add_item(file_menu, "새로 만들기(_N)", G_CALLBACK(on_new), ed, accel, GDK_KEY_n, GDK_CONTROL_MASK);
    add_item(file_menu, "열기(_O)...", G_CALLBACK(on_open), ed, accel, GDK_KEY_o, GDK_CONTROL_MASK);
    add_item(file_menu, "저장(_S)", G_CALLBACK(on_save), ed, accel, GDK_KEY_s, GDK_CONTROL_MASK);
    add_item(file_menu, "다른 이름으로 저장(_A)...", G_CALLBACK(on_save_as), ed, accel,
             GDK_KEY_s, GDK_CONTROL_MASK | GDK_SHIFT_MASK);
    gtk_menu_shell_append(GTK_MENU_SHELL(file_menu), gtk_separator_menu_item_new());
    add_item(file_menu, "종료(_Q)", G_CALLBACK(on_quit), ed, accel, GDK_KEY_q, GDK_CONTROL_MASK);

    add_item(edit_menu, "잘라내기(_T)", G_CALLBACK(on_cut), ed, accel, GDK_KEY_x, GDK_CONTROL_MASK);
    add_item(edit_menu, "복사(_C)", G_CALLBACK(on_copy), ed, accel, GDK_KEY_c, GDK_CONTROL_MASK);
    add_item(edit_menu, "붙여넣기(_P)", G_CALLBACK(on_paste), ed, accel, GDK_KEY_v, GDK_CONTROL_MASK);
    add_item(edit_menu, "모두 선택(_A)", G_CALLBACK(on_select_all), ed, accel, GDK_KEY_a, GDK_CONTROL_MASK);
    gtk_box_pack_start(GTK_BOX(vbox), menubar, FALSE, FALSE, 0);

    /* 텍스트 영역 (스크롤) */
    GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
    ed->view = gtk_text_view_new();
    gtk_text_view_set_monospace(GTK_TEXT_VIEW(ed->view), TRUE);
    gtk_text_view_set_left_margin(GTK_TEXT_VIEW(ed->view), 6);
    ed->buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(ed->view));
    gtk_container_add(GTK_CONTAINER(scroll), ed->view);
    gtk_box_pack_start(GTK_BOX(vbox), scroll, TRUE, TRUE, 0);

    /* 상태바 */
    ed->status = gtk_statusbar_new();
    gtk_box_pack_start(GTK_BOX(vbox), ed->status, FALSE, FALSE, 0);

    g_signal_connect(ed->buffer, "changed", G_CALLBACK(on_changed), ed);
    g_signal_connect(ed->buffer, "mark-set", G_CALLBACK(on_mark_set), ed);

    if (argc > 1) load_file(ed, argv[1]);
    update_title(ed);
    update_status(ed);

    gtk_widget_show_all(ed->window);
    gtk_main();

    g_free(ed->filename);
    g_free(ed);
    return 0;
}
