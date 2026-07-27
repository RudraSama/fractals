#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <xcb/xcb.h>

#include "random.h"

#define WIDTH    1000
#define HEIGHT   1000

#define MAX_ITER 10000000

int FRAME_ID = 0;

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

void draw_barnsley(uint8_t* buffer, uint32_t bytes_per_row) {
	double x = 0.f;
	double y = 0.f;
	double xn = 0.f;
	double yn = 0.f;


	double minX = -2.2;
	double maxX = 2.7;
	double minY = 0.0;
	double maxY = 10.0;

	for (uint32_t i = 0; i < MAX_ITER; i++) {
		double r = (double)_random(0, 1);

		if (r < 0.01) {
			xn = 0.f;
			yn = 0.16 * y;
		} else if (r < 0.86) {
			xn = 0.85 * x + 0.04 * y;
			yn = -0.04 * x + 0.85 * y + 1.6;
		} else if (r < 0.93) {
			xn = 0.2 * x - 0.26 * y;
			yn = 0.23 * x + 0.22 * y + 1.6;
		} else {
			xn = -0.15 * x + 0.28 * y;
			yn = 0.26 * x + 0.24 * y + 0.44;
		}
		int screenX = (int)((xn - minX) / (maxX - minX) * WIDTH);

		int screenY = HEIGHT - 1 - (int)((yn - minY) / (maxY - minY) * HEIGHT);

		uint32_t offset = screenX * 4 + screenY * bytes_per_row;

		buffer[offset + 0] = 0;
		buffer[offset + 1] = 0;
		buffer[offset + 2] = 255;

		x = xn;
		y = yn;
	}
}

int main() {
	init_genrand((unsigned)time(NULL));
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


	int quit = 0;

	int start_draw = 0;
	int points_count = 0;

	float tilt_x = 0.04;
	float tilt_vx = -0.001;
	float tilt_y = -0.04;
	float tilt_vy = 0.001;

	double minX = -3.2;
	double maxX = 3.7;
	double minY = 0.0;
	double maxY = 11.0;


	//	draw_barnsley(buffer, bytes_per_row);

	while (!quit) {
		xcb_generic_event_t* event = xcb_poll_for_event(conn);

		if (event) {
			switch (event->response_type & ~0x80) {
				case XCB_EXPOSE:
					start_draw = 1;
					break;
				case XCB_KEY_PRESS: {
					xcb_key_press_event_t* e = (xcb_key_press_event_t*)event;

					switch (e->detail) {
						case 9:
							// esc
							quit = 1;
							break;
					}
				}
			}
		}
		if (start_draw) {
			double x = 0.f;
			double y = 0.f;
			double xn = 0.f;
			double yn = 0.f;


			for (uint32_t i = 0; i < MAX_ITER; i++) {
				double r = (double)_random(0, 1);

				if (r < 0.01) {
					xn = 0.f;
					yn = 0.16 * y;
				} else if (r < 0.86) {
					xn = 0.85 * x + tilt_x * y;
					yn = tilt_y * x + 0.85 * y + 1.6;

				} else if (r < 0.93) {
					xn = 0.2 * x - 0.26 * y;
					yn = 0.23 * x + 0.22 * y + 1.6;
				} else {
					xn = -0.15 * x + 0.28 * y;
					yn = 0.26 * x + 0.24 * y + 0.44;
				}

				int screenX = (int)((xn - minX) / (maxX - minX) * WIDTH);

				int screenY =
				    HEIGHT - 1 - (int)((yn - minY) / (maxY - minY) * HEIGHT);

				if (screenX < WIDTH && screenX >= 0 && screenY < HEIGHT &&
				    screenY >= 0) {
					uint32_t offset = screenX * 4 + screenY * bytes_per_row;

					float t = yn / maxY;
					float t2 = (xn - minX) / (maxX - minX);


					buffer[offset + 0] = 255;
					buffer[offset + 1] = 255 * t;
					buffer[offset + 2] = 255 * t2;
				}


				x = xn;
				y = yn;
				points_count++;

				//				if (points_count > 100000) {
				//					xcb_put_image(conn,
				// XCB_IMAGE_FORMAT_Z_PIXMAP, pixmap, gc,
				// WIDTH, HEIGHT, 0, 0, 0, screen->root_depth,
				// total_bytes, buffer); 					xcb_copy_area(conn,
				// pixmap, window, gc, 0, 0, 0, 0, WIDTH, HEIGHT);
				//					xcb_flush(conn);
				//					points_count = 0;
				//				}
			}
			//			xcb_put_image(conn, XCB_IMAGE_FORMAT_Z_PIXMAP, pixmap,
			//gc, WIDTH, 			              HEIGHT, 0, 0, 0, screen->root_depth, total_bytes,
			//			              buffer);
			//			xcb_copy_area(conn, pixmap, window, gc, 0, 0, 0, 0,
			//WIDTH, HEIGHT); 			xcb_flush(conn);


			//			tilt_x += tilt_vx;
			//			tilt_y += tilt_vy;
			//
			//			if (tilt_x < -0.04 || tilt_x > 0.04) {
			//				tilt_vx = -tilt_vx;
			//			}
			//			if (tilt_y < -0.04 || tilt_y > 0.04) {
			//				tilt_vy = -tilt_vy;
			//			}

			save_frame(buffer, bytes_per_row);
			memset(buffer, 0, total_bytes);
			printf("%d\n", FRAME_ID);
			//
			//			maxX = maxX - (maxX - minX) * 0.02 * 0.2;
			//			minX = minX + (maxX - minX) * 0.05 * 0.2;
			//			minY = minY + (maxY - minY) * 0.05 * 0.2;
			//			maxY = maxY - (maxY - minY) * 0.02 * 0.2;
			//
			//
			if (FRAME_ID == 1) quit = 1;
		}
		start_draw = 1;
	}


	xcb_free_pixmap(conn, pixmap);
	xcb_free_gc(conn, gc);
	xcb_disconnect(conn);
	free(buffer);
	return 0;
}
