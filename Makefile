CC      = gcc
CFLAGS  = -Wall -O2
LDLIBS  = -lpthread
GTKFLAGS = `pkg-config --cflags --libs gtk+-3.0`

BINS = 01_thread_basic/thread_basic \
       02_bounded_buffer/bounded_buffer \
       03_hello_parent_child/hello_pc \
       04_socket_basic/echo_server 04_socket_basic/echo_client \
       05_chat/chat_server 05_chat/chat_client \
       06_webserver/webserver 06_webserver/www/cgi-bin/form.cgi
GTKBINS = 07_gtk_basic/gtk_basic 08_gtk_editor/editor

all: $(BINS)
gtk: $(GTKBINS)

06_webserver/www/cgi-bin/form.cgi: 06_webserver/form.c
	$(CC) $(CFLAGS) -o $@ $<

07_gtk_basic/gtk_basic: 07_gtk_basic/gtk_basic.c
	$(CC) $(CFLAGS) -o $@ $< $(GTKFLAGS)
08_gtk_editor/editor: 08_gtk_editor/editor.c
	$(CC) $(CFLAGS) -o $@ $< $(GTKFLAGS)

%: %.c
	$(CC) $(CFLAGS) -o $@ $< $(LDLIBS)

clean:
	rm -f $(BINS) $(GTKBINS)

.PHONY: all gtk clean
