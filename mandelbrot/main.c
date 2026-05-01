#include <complex.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <xcb/xcb.h>


#define WIDTH  1920
#define HEIGHT 1920

void update_pixmap(double x_start, double x_stop, double y_start, double y_stop,
                   uint8_t* buffer, uint32_t bytes_per_row, double* x_l,
                   double* y_l) {
	double x_step = (x_stop - x_start) / (double)(WIDTH - 1);
	double y_step = (y_stop - y_start) / (double)(HEIGHT - 1);


	x_l[0] = x_start;
	for (uint32_t i = 1; i < WIDTH; i++) {
		x_l[i] = x_l[i - 1] + x_step;
	}

	y_l[0] = y_start;
	for (uint32_t i = 1; i < HEIGHT; i++) {
		y_l[i] = y_l[i - 1] + y_step;
	}

	for (uint32_t y = 0; y < HEIGHT; y++) {
		for (uint32_t x = 0; x < WIDTH; x++) {
			double complex c = x_l[x] + y_l[y] * I;
			double complex z = 0;

			uint32_t offset = x * 4 + y * bytes_per_row;


			uint32_t i = 0;
			while (i < 50) {
				z = z * z + c;
				double img = cimag(z);
				double real = creal(z);
				double mg = real * real + img * img;
				if (mg > 4.0) {
					int k = (int)(mg * 100);
					buffer[offset + 0] = (i * 9) % 255;
					buffer[offset + 1] = (i * 5) % 255;
					buffer[offset + 2] = (i * 3) % 255;
					break;
				}
				if (mg < 1) {
					int k = (int)(mg * 100);
					buffer[offset + 0] = (k * i * 8) % 255;
					buffer[offset + 1] = (k * i * 2) % 255;
					buffer[offset + 2] = (k * i * 8) % 255;
				}
				if (mg < 0.5) {
					int k = (int)(mg * 100);
					buffer[offset + 0] = (k * i * 2) % 255;
					buffer[offset + 1] = (k * i * 2) % 255;
					buffer[offset + 2] = (k * i * 9) % 255;
				}
				i++;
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

	char* wm_class = "xcb_win\0XCB_WIN";
	xcb_change_property(conn, XCB_PROP_MODE_REPLACE, window, XCB_ATOM_WM_CLASS,
	                    XCB_ATOM_STRING, 8, 15, wm_class);



	xcb_gcontext_t gc = xcb_generate_id(conn);

	uint32_t gc_mask = XCB_GC_FOREGROUND | XCB_GC_BACKGROUND;
	uint32_t gc_values[] = {screen->black_pixel, screen->white_pixel};
	xcb_create_gc(conn, gc, window, gc_mask, gc_values);

	xcb_flush(conn);

	uint32_t bytes_per_row = WIDTH * 4;
	uint32_t total_bytes = HEIGHT * bytes_per_row;

	uint8_t* buffer = malloc(total_bytes);
	if (buffer == NULL) {
		xcb_free_gc(conn, gc);
		xcb_disconnect(conn);
		return 0;
	}

	xcb_pixmap_t pixmap = xcb_generate_id(conn);
	xcb_create_pixmap(conn, screen->root_depth, pixmap, window, WIDTH, HEIGHT);


	double x_start = -2;
	double x_stop = 1;

	double y_start = -1.5;
	double y_stop = 2;

	double* x_l = malloc(sizeof(double) * WIDTH);
	if (x_l == NULL) {
		xcb_free_gc(conn, gc);
		xcb_disconnect(conn);
		free(buffer);
		return 0;
	}
	double* y_l = malloc(sizeof(double) * HEIGHT);
	if (y_l == NULL) {
		xcb_free_gc(conn, gc);
		xcb_disconnect(conn);
		free(buffer);
		return 0;
	}

	int quit = 0;
	int redraw = 1;
	int zooming = 0;

	uint32_t x = 0;
	uint32_t y = 0;

	double cx = 0;
	double cy = 0;

	int zoom_frame_count = 5;
	double zoom = 0.0;
	while (!quit) {
		xcb_generic_event_t* event = xcb_poll_for_event(conn);

		if (event) {
			switch (event->response_type & ~0x80) {
				case XCB_EXPOSE:
					xcb_put_image(conn, XCB_IMAGE_FORMAT_Z_PIXMAP, pixmap, gc,
					              WIDTH, HEIGHT, 0, 0, 0, screen->root_depth,
					              total_bytes, buffer);
					xcb_copy_area(conn, pixmap, window, gc, 0, 0, 0, 0, WIDTH,
					              HEIGHT);
					xcb_flush(conn);
					break;
				case XCB_KEY_PRESS:
					xcb_key_press_event_t* env = (xcb_key_press_event_t*)event;
					if (env->detail == 9) quit = 1;
					break;
				case XCB_BUTTON_PRESS:
					env = (xcb_key_press_event_t*)event;
					x = env->event_x;
					y = env->event_y;


					if (env->detail == 1) {
						cx = x_start + (double)x / WIDTH * (x_stop - x_start);
						cy = y_start + (double)y / HEIGHT * (y_stop - y_start);

						double width = (x_stop - x_start) * 0.5;

						zoom =
						    (double)pow((width / ((x_stop - x_start))),
						                ((double)1 / (double)zoom_frame_count));

						zooming = 1;
					} else {
						x_start = -2;
						x_stop = 2;
						y_start = -2;
						y_stop = 2;
					}

					redraw = 1;

					break;
			}
		}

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

		if (zooming) {
			double width = (x_stop - x_start) * zoom;
			double height = (y_stop - y_start) * zoom;

			x_start = cx - width / 2;
			x_stop = cx + width / 2;

			y_start = cy - height / 2;
			y_stop = cy + height / 2;
			redraw = 1;
			zoom_frame_count--;
			if (zoom_frame_count == 0) {
				redraw = 0;
				zoom_frame_count = 5;
				zooming = 0;
			}
		}
	}
	xcb_free_pixmap(conn, pixmap);
	xcb_free_gc(conn, gc);
	xcb_disconnect(conn);
	free(buffer);
	return 0;
}
