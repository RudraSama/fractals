#include <complex.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <xcb/xcb.h>

#define WIDTH    1920
#define HEIGHT   1920
#define MAX_ITER 100

int RECORD = 0;
int FRAME_ID = 0;

uint64_t frame_count = 0;
uint64_t time_count = 0;
uint64_t frame_itr = 0;

uint64_t get_milis() {
	struct timespec ts = {0, 0};
	clock_gettime(CLOCK_MONOTONIC, &ts);

	uint64_t nsec = ts.tv_nsec / 1000000;
	uint64_t sec = (uint64_t)ts.tv_sec * 1000;
	return nsec + sec;
}

void save_frame(uint8_t* buffer, uint32_t bytes_per_row) {
	char filename[64];
	sprintf(filename, "frame_%05d.ppm", FRAME_ID++);

	FILE* f = fopen(filename, "wb");
	fprintf(f, "P6\n%d %d\n255\n", WIDTH, HEIGHT);

	for (uint32_t y = 0; y < HEIGHT; y++) {
		for (uint32_t x = 0; x < WIDTH; x++) {
			uint32_t offset = x * 4 + y * bytes_per_row;

			uint8_t r = buffer[offset + 2];
			uint8_t g = buffer[offset + 1];
			uint8_t b = buffer[offset + 0];

			fwrite(&r, 1, 1, f);
			fwrite(&g, 1, 1, f);
			fwrite(&b, 1, 1, f);
		}
	}

	fclose(f);
}

void update_pixmap(double x_start, double x_stop, double y_start, double y_stop,
                   uint8_t* buffer, uint32_t bytes_per_row, double* x_l,
                   double* y_l) {
	double x_step = (x_stop - x_start) / (WIDTH - 1);
	double y_step = (y_stop - y_start) / (HEIGHT - 1);

	x_l[0] = x_start;
	for (uint32_t i = 1; i < WIDTH; i++) x_l[i] = x_l[i - 1] + x_step;

	y_l[0] = y_start;
	for (uint32_t i = 1; i < HEIGHT; i++) y_l[i] = y_l[i - 1] + y_step;

	for (uint32_t y = 0; y < HEIGHT; y++) {
		for (uint32_t x = 0; x < WIDTH; x++) {
			double complex c = x_l[x] + y_l[y] * I;

			double zx = 0;
			double zy = 0;

			uint32_t offset = x * 4 + y * bytes_per_row;

			uint32_t i = 0;
			while (i < MAX_ITER) {
				double t = zx * zx - zy * zy + creal(c);
				zy = fabs(2 * zx * zy) + cimag(c);
				zx = t;

				buffer[offset + 0] = (0) % 0xFF;
				buffer[offset + 1] = (0) % 0xFF;
				buffer[offset + 2] = (0) % 0xFF;

				if (zx * zx + zy * zy > 4.0) {
					buffer[offset + 0] = (i * 3) % 0x07;
					buffer[offset + 1] = (i * 0) % 0x56;
					buffer[offset + 2] = (i * 3) % 0xFB;
					break;
				}

				i++;
			}

			if (i == MAX_ITER) {
				buffer[offset + 0] = 0;
				buffer[offset + 1] = 0;
				buffer[offset + 2] = 0;
				buffer[offset + 3] = 0;
			}
		}
	}
}

int main() {
	xcb_connection_t* conn = xcb_connect(NULL, NULL);
	xcb_screen_t* screen = xcb_setup_roots_iterator(xcb_get_setup(conn)).data;

	xcb_window_t window = xcb_generate_id(conn);

	uint32_t mask = XCB_CW_BACK_PIXEL | XCB_CW_EVENT_MASK;
	uint32_t values[] = {screen->black_pixel, XCB_EVENT_MASK_EXPOSURE |
	                                              XCB_EVENT_MASK_KEY_PRESS |
	                                              XCB_EVENT_MASK_BUTTON_PRESS};

	xcb_create_window(conn, XCB_COPY_FROM_PARENT, window, screen->root, 0, 0,
	                  WIDTH, HEIGHT, 0, XCB_WINDOW_CLASS_INPUT_OUTPUT,
	                  screen->root_visual, mask, values);

	xcb_map_window(conn, window);

	xcb_gcontext_t gc = xcb_generate_id(conn);
	uint32_t gc_values[] = {screen->black_pixel, screen->white_pixel};
	xcb_create_gc(conn, gc, window, XCB_GC_FOREGROUND | XCB_GC_BACKGROUND,
	              gc_values);

	xcb_flush(conn);

	uint32_t bytes_per_row = WIDTH * 4;
	uint32_t total_bytes = HEIGHT * bytes_per_row;

	uint8_t* buffer = malloc(total_bytes);
	double* x_l = malloc(sizeof(double) * WIDTH);
	double* y_l = malloc(sizeof(double) * HEIGHT);

	xcb_pixmap_t pixmap = xcb_generate_id(conn);
	xcb_create_pixmap(conn, screen->root_depth, pixmap, window, WIDTH, HEIGHT);

	char* wm_class = "xcb_win\0XCB_WIN";
	xcb_change_property(conn, XCB_PROP_MODE_REPLACE, window, XCB_ATOM_WM_CLASS,
	                    XCB_ATOM_STRING, 8, 15, wm_class);


	double x_start = -2, x_stop = 1;
	double y_start = -2, y_stop = 1;

	int redraw = 1;
	int quit = 0;

	uint64_t start = get_milis();

	while (!quit) {
		xcb_generic_event_t* event = xcb_poll_for_event(conn);

		if (event) {
			switch (event->response_type & ~0x80) {
				case XCB_EXPOSE:
					redraw = 1;
					break;

				case XCB_KEY_PRESS: {
					xcb_key_press_event_t* e = (xcb_key_press_event_t*)event;

					double shift = 0.001;

					switch (e->detail) {
						case 9:
							quit = 1;
							printf("%llu\n", frame_count);
							printf("%llu\n", time_count);
							break;
						case 111:
							// up
							y_start = y_start + (double)shift;
							y_stop = y_stop + (double)shift;
							redraw = 1;
							break;
						case 116:
							// down;
							y_start = y_start - (double)shift;
							y_stop = y_stop - (double)shift;
							redraw = 1;
							break;
						case 113:
							// left
							x_start = x_start - (double)shift;
							x_stop = x_stop - (double)shift;
							redraw = 1;
							break;
						case 114:
							// right
							x_start = x_start + (double)shift;
							x_stop = x_stop + (double)shift;
							redraw = 1;
							break;
						case 27:
							RECORD = !RECORD;
							printf("Recording: %s\n", RECORD ? "ON" : "OFF");
							break;
						default:
							break;
					}

					break;
				}

				case XCB_BUTTON_PRESS: {
					xcb_button_press_event_t* e =
					    (xcb_button_press_event_t*)event;

					uint32_t x = e->event_x;
					uint32_t y = e->event_y;

					if (e->detail == 1) {
						double cx = x_start + (double)x / (WIDTH - 1) *
						                          (x_stop - x_start);
						double cy = y_start + (double)y / (HEIGHT - 1) *
						                          (y_stop - y_start);

						double zoom = 0.3;

						double w = (x_stop - x_start) * zoom;
						double h = (y_stop - y_start) * zoom;

						x_start = cx - w / 2;
						x_stop = cx + w / 2;
						y_start = cy - h / 2;
						y_stop = cy + h / 2;

					} else {
						x_start = -2;
						x_stop = 1;
						y_start = -2;
						y_stop = 1;
					}

					redraw = 1;
					break;
				}
			}
			free(event);
		}

		uint64_t start2 = get_milis();

		if (redraw) {
			update_pixmap(x_start, x_stop, y_start, y_stop, buffer,
			              bytes_per_row, x_l, y_l);

			xcb_put_image(conn, XCB_IMAGE_FORMAT_Z_PIXMAP, pixmap, gc, WIDTH,
			              HEIGHT, 0, 0, 0, screen->root_depth, total_bytes,
			              buffer);

			xcb_copy_area(conn, pixmap, window, gc, 0, 0, 0, 0, WIDTH, HEIGHT);

			xcb_flush(conn);

			redraw = 0;
		}

		uint64_t end = get_milis();

		if (((end - start) - (end - start2)) >= 2) {
			if (RECORD) {
				while (frame_itr < 15) {
					printf("%llu\n", frame_itr);
					save_frame(buffer, bytes_per_row);
					frame_count++;
					time_count = time_count + ((end - start) - (end - start2));
					frame_itr++;
				}
				frame_itr = 0;
			}
			start = get_milis();
		}
	}

	free(buffer);
	free(x_l);
	free(y_l);

	xcb_free_pixmap(conn, pixmap);
	xcb_free_gc(conn, gc);
	xcb_disconnect(conn);

	return 0;
}
