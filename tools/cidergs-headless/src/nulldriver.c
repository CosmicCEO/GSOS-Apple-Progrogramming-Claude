// Null platform driver for cidergs-headless: no window, no sound device, no serial.
// Replaces what xdriver.c / the Swift front end provide to the KEGS core.
#include "defc.h"

void scc_serial_unix_open(int port) { }
void scc_serial_unix_close(int port) { }
void scc_serial_unix_change_params(int port) { }
void scc_serial_unix_fill_readbuf(dword64 dfcyc, int port, int space_left) { }
void scc_serial_unix_empty_writebuf(int port) { }
void scc_socket_open(dword64 dfcyc, int port, int cfg) { }
void scc_socket_close(int port) { }
void scc_socket_fill_readbuf(dword64 dfcyc, int port, int space_left) { }
void scc_socket_empty_writebuf(dword64 dfcyc, int port) { }

void x_dialog_create_kegs_conf(const char *str) { }
int x_show_alert(int is_fatal, const char *str)
{
	fprintf(stderr, "cgh alert (fatal=%d): %s\n", is_fatal, str);
	return 0;
}
void x_update_color(int col_num, int red, int green, int blue, word32 rgb) { }
void x_update_physical_colormap(void) { }
void xdriver_end(void) { }
void x_get_kimage(Kimage *kimage_ptr) { }
void dev_video_init(void) { }
void x_redraw_status_lines(void) { }
void x_push_kimage(Kimage *kimage_ptr, int destx, int desty, int srcx, int srcy, int width, int height) { }
void x_push_done(void) { }
