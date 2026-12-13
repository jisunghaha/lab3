/*
 * gtk_basic.c - GTK+3 기본 위젯/시그널 실습
 *   GtkWindow, GtkGrid, GtkLabel, GtkEntry, GtkButton, GtkCheckButton, GtkMessageDialog
 *
 * build: gcc -Wall -o gtk_basic gtk_basic.c `pkg-config --cflags --libs gtk+-3.0`
 */
#include <gtk/gtk.h>

static GtkWidget *entry, *label, *check;
static int click_count = 0;

static void on_hello(GtkWidget *w, gpointer data)
{
    (void)w; (void)data;
    const char *name = gtk_entry_get_text(GTK_ENTRY(entry));
    char buf[256];
    click_count++;
    if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(check)))
        g_snprintf(buf, sizeof(buf), "HELLO, %s!!  (clicked %d)",
                   *name ? name : "WORLD", click_count);
    else
        g_snprintf(buf, sizeof(buf), "Hello, %s!  (clicked %d)",
                   *name ? name : "world", click_count);
    gtk_label_set_text(GTK_LABEL(label), buf);
}

static void on_about(GtkWidget *w, gpointer win)
{
    (void)w;
    GtkWidget *dlg = gtk_message_dialog_new(GTK_WINDOW(win), GTK_DIALOG_MODAL,
                                            GTK_MESSAGE_INFO, GTK_BUTTONS_OK,
                                            "Lab3 GTK+3 예제");
    gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(dlg),
                                             "GTK 버전 %d.%d.%d",
                                             gtk_get_major_version(),
                                             gtk_get_minor_version(),
                                             gtk_get_micro_version());
    gtk_dialog_run(GTK_DIALOG(dlg));
    gtk_widget_destroy(dlg);
}

int main(int argc, char *argv[])
{
    gtk_init(&argc, &argv);

    GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(win), "GTK Basic");
    gtk_window_set_default_size(GTK_WINDOW(win), 360, 180);
    gtk_container_set_border_width(GTK_CONTAINER(win), 12);
    g_signal_connect(win, "destroy", G_CALLBACK(gtk_main_quit), NULL);

    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 8);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 8);
    gtk_container_add(GTK_CONTAINER(win), grid);

    gtk_grid_attach(GTK_GRID(grid), gtk_label_new("이름:"), 0, 0, 1, 1);
    entry = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(entry), "이름을 입력하세요");
    gtk_widget_set_hexpand(entry, TRUE);
    gtk_grid_attach(GTK_GRID(grid), entry, 1, 0, 2, 1);

    check = gtk_check_button_new_with_label("대문자로 인사");
    gtk_grid_attach(GTK_GRID(grid), check, 1, 1, 2, 1);

    GtkWidget *hello = gtk_button_new_with_label("Say Hello");
    GtkWidget *about = gtk_button_new_with_label("About");
    GtkWidget *quit  = gtk_button_new_with_label("Quit");
    gtk_grid_attach(GTK_GRID(grid), hello, 0, 2, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), about, 1, 2, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), quit,  2, 2, 1, 1);

    label = gtk_label_new("버튼을 눌러보세요");
    gtk_grid_attach(GTK_GRID(grid), label, 0, 3, 3, 1);

    g_signal_connect(hello, "clicked", G_CALLBACK(on_hello), NULL);
    g_signal_connect(entry, "activate", G_CALLBACK(on_hello), NULL);
    g_signal_connect(about, "clicked", G_CALLBACK(on_about), win);
    g_signal_connect(quit,  "clicked", G_CALLBACK(gtk_main_quit), NULL);

    gtk_widget_show_all(win);
    gtk_main();
    return 0;
}
